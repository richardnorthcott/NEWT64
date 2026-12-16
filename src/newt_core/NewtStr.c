/**
 * @file	NewtStr.c
 * @brief   文字列処理
 *
 * @author  M.Nukui
 * @date	2004-01-25
 *
 * Copyright (C) 2003-2004 M.Nukui All rights reserved.
 */


/* ヘッダファイル */
#define _GNU_SOURCE
#include <string.h>

#include "config.h"

#include "NewtCore.h"
#include "NewtStr.h"

#ifdef WIN32
#include <shlwapi.h>
#endif


/* 関数プロトタイプ */
static newtRef  NewtParamStr(char * baseStr, size_t baseStrLen, newtRefArg paramStrArray, bool ifthen);
static bool		NewtBeginsWith(const char * str, const char * sub);
static bool		NewtEndsWith(const char * str, const char * sub);


#if 0
#pragma mark -
#endif
/*------------------------------------------------------------------------*/
/** ベース文字列のパラメータを置き換えて新しい文字列を作成する
 *
 * @param baseStr		[in] ベース文字列（C文字列）
 * @param baseStrLen	[in] ベース文字列の長さ
 * @param paramStrArray [in] パラメータ配列
 * @param ifthen		[in] 条件処理
 *
 * @return 文字列オブジェクト
 */

// ParamStr's conditionals nest, as on Newton OS: "^?n" is followed by
// the text for a parameter that is there, "|", the text for one that is
// missing (nil or an empty string) and "|"; a conditional inside either text
// takes its own two bars. A missing bar ends the text at the end of the
// string. "^^" is a caret; "^?" and a character that is not a digit are
// left out; any other caret stays.

static bool NewtParamDigit(const char * s, size_t i, size_t end)
{
    return i < end && '0' <= s[i] && s[i] <= '9';
}

static size_t NewtParamBar(const char * s, size_t i, size_t end);

// The end of the conditional at i ("^?n..."): after its second bar.
static size_t NewtParamSkip(const char * s, size_t i, size_t end)
{
    size_t	b1 = NewtParamBar(s, i + 3, end);

    if (end <= b1) return end;

    size_t	b2 = NewtParamBar(s, b1 + 1, end);

    return end <= b2 ? end : b2 + 1;
}

// The next bar of this level from i (end when there is none).
static size_t NewtParamBar(const char * s, size_t i, size_t end)
{
    while (i < end)
    {
        if (s[i] == '^' && i + 1 < end)
        {
            if (s[i + 1] == '?' && NewtParamDigit(s, i + 2, end))
                i = NewtParamSkip(s, i, end);
            else
                i += 2;
            continue;
        }

        if (s[i] == '|')
            return i;

        i++;
    }

    return end;
}

static void NewtParamAppend(newtRefArg dstStr, const char * s, size_t start, size_t end, newtRefArg params)
{
    size_t	i = start, run = start;
    uint32_t	count = NewtRefIsArray(params) ? NewtArrayLength(params) : 0;

    while (i < end)
    {
        if (s[i] != '^' || end <= i + 1)
        {
            i++;
            continue;
        }

        if (run < i) NewtStrCat2(dstStr, (char *)&s[run], i - run);

        char	c = s[i + 1];

        if ('0' <= c && c <= '9')
        {
            uint32_t	n = (uint32_t)(c - '0');
            newtRefVar	r = n < count ? NewtGetArraySlot(params, n) : kNewtRefNIL;

            if (NewtRefIsNotNIL(r))
                NcStrCat(dstStr, r);

            i += 2;
        }
        else if (c == '^')
        {
            NewtStrCat2(dstStr, "^", 1);
            i += 2;
        }
        else if (c == '?' && NewtParamDigit(s, i + 2, end))
        {
            uint32_t	n = (uint32_t)(s[i + 2] - '0');
            newtRefVar	r = n < count ? NewtGetArraySlot(params, n) : kNewtRefNIL;
            size_t	truePos = i + 3;
            size_t	b1 = NewtParamBar(s, truePos, end);
            size_t	falsePos = b1 < end ? b1 + 1 : end;
            size_t	b2 = b1 < end ? NewtParamBar(s, falsePos, end) : end;

            // an empty string counts as missing (a phone format's "^?2x^2|"
            // leaves out an empty extension)
            if (NewtRefIsNotNIL(r) && ! (NewtRefIsString(r) && NewtStringLength(r) == 0))
                NewtParamAppend(dstStr, s, truePos, b1, params);
            else
                NewtParamAppend(dstStr, s, falsePos, b2, params);

            i = b2 < end ? b2 + 1 : end;
        }
        else if (c == '?')
        {
            i = i + 3 < end ? i + 3 : end;
        }
        else
        {
            NewtStrCat2(dstStr, "^", 1);
            i += 1;
        }

        run = i;
    }

    if (run < end) NewtStrCat2(dstStr, (char *)&s[run], end - run);
}

newtRef NewtParamStr(char * baseStr, size_t baseStrLen, newtRefArg paramStrArray, bool ifthen)
{
    newtRefVar	dstStr = NewtMakeString("", false);

    NewtParamAppend(dstStr, baseStr, 0, baseStrLen, paramStrArray);
    return dstStr;
}


/*------------------------------------------------------------------------*/
/** 文字列の前半部が部分文字列と一致するかチェックする
 *
 * @param str		[in] 文字列
 * @param sub		[in] 部分文字列
 *
 * @retval			true	前半部が部分文字列と一致する
 * @retval			false	前半部が部分文字列と一致しない
 */

bool NewtBeginsWith(const char * str, const char * sub)
{
    int32_t	len;
    int32_t	sublen;
    
    len = (int32_t)strlen(str);
    sublen = (int32_t)strlen(sub);
    
    if (len < sublen)
        return false;
    else
        return (strncasecmp(str, sub, sublen) == 0);
}


/*------------------------------------------------------------------------*/
/** 文字列の最後尾が部分文字列と一致するかチェックする
 *
 * @param str		[in] 文字列
 * @param sub		[in] 部分文字列
 *
 * @retval			true	最後尾が部分文字列と一致する
 * @retval			false	最後尾が部分文字列と一致しない
 */

bool NewtEndsWith(const char * str, const char * sub)
{
    size_t	len = strlen(str);
    size_t	sublen = strlen(sub);
    
    // a suffix longer than the string read before it (the offset was unsigned)
    if (len < sublen)
        return false;
    else
        return (strcasecmp(str + len - sublen, sub) == 0);
}


#if 0
#pragma mark -
#endif
/*------------------------------------------------------------------------*/
/** 整数を文字に変換する
 *
 * @param rcvr		[in] レシーバ
 * @param r			[in] 整数
 *
 * @return			文字
 *
 * @note			グローバル関数用
 */

newtRef NsChr(newtRefArg rcvr, newtRefArg r)
{
    if (! NewtRefIsInteger(r))
        return NewtThrow(kNErrNotAnInteger, r);
    
    return NewtMakeCharacter((newtUniChar)NewtRefToInteger(r));
}


/*------------------------------------------------------------------------*/
/** 文字を整数に変換する
 *
 * @param rcvr		[in] レシーバ
 * @param r			[in] 文字
 *
 * @return			整数
 *
 * @note			グローバル関数用
 */

newtRef NsOrd(newtRefArg rcvr, newtRefArg r)
{
    if (! NewtRefIsCharacter(r))
        return NewtThrow(kNErrNotAnInteger, r);
    
    return NewtMakeInteger(NewtRefToCharacter(r));
}


#if 0
#pragma mark -
#endif
/*------------------------------------------------------------------------*/
/** 文字列の長さを取得
 *
 * @param rcvr		[in] レシーバ
 * @param r			[in] 文字列オブジェクト
 *
 * @return			文字列の長さ
 *
 * @note			グローバル関数用
 */

newtRef NsStrLen(newtRefArg rcvr, newtRefArg r)
{
    if (! NewtRefIsString(r))
        return NewtThrow(kNErrNotAString, r);
    
    // in UTF-16 code units, as on Newton OS
    return NewtMakeInteger(NewtStrUnitLength(r));
}


/*------------------------------------------------------------------------*/
/** オブジェクトを表示可能な文字列に変換する
 *
 * @param rcvr		[in] レシーバ
 * @param r			[in] オブジェクト
 *
 * @return			文字列オブジェクト
 *
 * @note			グローバル関数用
 */

newtRef NsSPrintObject(newtRefArg rcvr, newtRefArg r)
{
    newtRefVar	str;
    
    str = NSSTR("");
    
    NcStrCat(str, r);
    
    return str;
}


/*------------------------------------------------------------------------*/
/** 文字列を指定の区切り文字で分解する
 *
 * @param rcvr		[in] レシーバ
 * @param r			[in] 文字列オブジェクト
 * @param sep		[in] 区切り文字
 *
 * @return			配列オブジェクト
 *
 * @note			グローバル関数用
 */

newtRef NsSplit(newtRefArg rcvr, newtRefArg r, newtRefArg sep)
{
    newtRefVar  result;
    
    if (! NewtRefIsString(r))
        return NewtThrow(kNErrNotAString, r);
    
    switch (NewtGetRefType(sep, true))
    {
        case kNewtCharacter:
        {
            newtRefVar  v;
            char *		next;
            char *		s;
            int			c;
            
            s = NewtRefToString(r);
            c = NewtRefToCharacter(sep);
            
            result = NewtMakeArray(kNewtRefUnbind, 0);
            
            while (*s)
            {
                next = strchr(s, c);
                if (next == NULL) break;
                
                v = NewtMakeString2(s, (uint32_t)(next - s), false);
                NcAddArraySlot(result, v);
                s = next + 1;
            }
            
            if (s == NewtRefToString(r))
                v = r;
            else
                v = NSSTR(s);
            
            NcAddArraySlot(result, v);
        }
            break;
            
        default:
        {
            newtRefVar	initObj[] = {r};
            
            result = NewtMakeArray2(kNewtRefNIL, sizeof(initObj) / sizeof(newtRefVar), initObj);
        }
            break;
    }
    
    return result;
}

newtRef NsStrPos(newtRefArg rcvr, newtRefArg haystack, newtRefArg needle, newtRefArg start)
{
    if (! NewtRefIsString(haystack))
        return NewtThrow(kNErrNotAString, haystack);
    
    char *s = NewtRefToString(haystack);
    
    if (!NewtRefIsInteger(start)) {
        return NewtThrow(kNErrNotAnInteger, start);
    }
    
    // start and the result count UTF-16 code units, as on Newton OS
    int64_t from = NewtRefToInteger(start);
    uint32_t n = (uint32_t)strlen(s);
    
    if (from < 0 || from >= NewtStrUnitCount(s, n)) {
        return kNewtRefNIL;
    }
    
    uint32_t offset = NewtStrUnitToByte(s, n, (uint32_t)from, NULL);
    const char *match = NULL;
    
    if (NewtRefIsString(needle)) {
        const char *c = NewtRefToString(needle);
        match = strcasestr(s + offset, c);
    }
    else if (NewtRefIsCharacter(needle)) {
        char c[8];
        c[NewtStrEncodeChar(NewtRefToCharacter(needle), c)] = 0;
        match = strstr(s + offset, c);
    }
    else {
        return NewtThrow(kNErrNotAString, needle);
    }
    
    
    if (match == NULL) {
        return kNewtRefNIL;
    }
    
    return NewtMakeInteger(NewtStrByteToUnit(s, n, (uint32_t)(match - s)));
}

newtRef NsStrReplace(newtRefArg rcvr, newtRefArg string, newtRefArg substr, newtRefArg replacement, newtRefArg count) {
    const char *ins;    // the next insert point
    char *tmp;    // varies
    int len_rep;  // length of rep
    int len_with; // length of with
    int len_front; // distance between rep and end of last rep
    
    int occurences;    // number of replacements
    
    if (! NewtRefIsString(string))
        return NewtThrow(kNErrNotAString, string);
    if (! NewtRefIsString(substr))
        return NewtThrow(kNErrNotAString, substr);
    if (! NewtRefIsString(replacement))
        return NewtThrow(kNErrNotAString, replacement);
    
    const char *orig = NewtRefToString(string);
    const char *rep = NewtRefToString(substr);
    const char *with = NewtRefToString(replacement);
    
    ins = orig;
    
    // count == 0 ? nothing to do
    // count == nil ? replace all occurences
    
    
    len_with = (uint32_t)strlen(with);
    len_rep = (uint32_t)strlen(rep);
    
    if (len_rep == 0) {
        return NewtMakeInteger(0);
    }
    
    for (occurences = 0; (tmp = strstr(ins, rep)); ++occurences) {
        ins = tmp + len_rep;
    }
    
    if (NewtRefIsInteger(count)) {
        if (occurences > NewtRefToInteger(count)) {
            occurences = (int)NewtRefToInteger(count);
        }
    }
    
    if (occurences == 0) {
        return NewtMakeInteger(0);
    }
    
    int mallocLen = (int)strlen(orig) + (len_with - len_rep) * occurences + 1;
    char *result = tmp = calloc(mallocLen, sizeof(char *));
    
    if (!tmp) {
        return NewtThrow(kNErrOutOfObjectMemory, rcvr);
    }
    
    int remaining = occurences;
    while (remaining--) {
        ins = strstr(orig, rep);
        len_front = (int)(ins - orig);
        strncpy(tmp, orig, len_front);
        tmp+=len_front;
        strncpy(tmp, with, len_with);
        tmp+=len_with;
        orig += len_front + len_rep;
    }
    strcpy(tmp, orig);
    
    orig = NewtRefToString(string);
    NewtSetLength(string, (int)strlen(result));
    strcpy(NewtRefToData(string), result);
    free(result);
    
    return NewtMakeInteger(occurences);
}

/*------------------------------------------------------------------------*/
/** ベース文字列のパラメータを置き換えて新しい文字列を作成する
 *
 * @param rcvr			[in] レシーバ
 * @param baseString	[in] ベース文字列
 * @param paramStrArray [in] パラメータ配列
 *
 * @return			文字列オブジェクト
 *
 * @note			グローバル関数用
 */

newtRef NsParamStr(newtRefArg rcvr, newtRefArg baseString, newtRefArg paramStrArray)
{
    if (! NewtRefIsString(baseString))
        return NewtThrow(kNErrNotAString, baseString);
    
    if (! NewtRefIsArray(paramStrArray))
        return NewtThrow(kNErrNotAnArray, paramStrArray);
    
    return NewtParamStr(NewtRefToString(baseString), NewtStringLength(baseString), paramStrArray, true);
}

/*------------------------------------------------------------------------*/
/**
 * Extract the substring of a string.
 *
 * @param rcvr	self (ignored).
 * @param r		the string to create a substring of.
 * @param start	the offset of the first character of the substring.
 * @param count	the number of characters to extract or NIL to go til the end.
 * @return a new string
 *
 * @note highly unefficient.
 */

newtRef NsSubStr(newtRefArg rcvr, newtRefArg r, newtRefArg start, newtRefArg count)
{
    int64_t theStart, theEnd;
    uint32_t theLen;
    
    (void) rcvr;
    
    /* check parameters */
    if (! NewtRefIsString(r))
        return NewtThrow(kNErrNotAString, r);
    if (! NewtRefIsInteger(start))
        return NewtThrow(kNErrNotAnInteger, start);
    
    // start and count are UTF-16 code units, as on Newton OS, and the
    // substring keeps the string's class (a 'homePhone's is a 'homePhone).
    theLen = NewtStrUnitLength(r);
    theStart = NewtRefToInteger(start);
    if (theStart < 0) theStart = 0;
    if (theStart > theLen) theStart = theLen;
    
    if (!NewtRefIsNIL(count))
    {
        if (!NewtRefIsInteger(count))
        {
            return NewtThrow(kNErrNotAnInteger, count);
        }
        theEnd = theStart + NewtRefToInteger(count);
        if (theEnd > theLen) theEnd = theLen;
        if (theEnd < theStart) theEnd = theStart;
    } else {
        theEnd = theLen;
    }
    
    return NewtStrSubUnits(r, (uint32_t)theStart, (uint32_t)theEnd, NcClassOf(r));
}

/*------------------------------------------------------------------------*/
/**
 * Determine if two strings are equal, ignoring case.
 *
 * @param rcvr	self (ignored).
 * @param a		the first string to consider.
 * @param b		the second string to consider.
 * @return true if the two strings are equal, nil otherwise.
 */

newtRef NsStrEqual(newtRefArg rcvr, newtRefArg a, newtRefArg b)
{
    char* aString;
    char* bString;
    newtRefVar theResult = kNewtRefNIL;
    
    (void) rcvr;
    
    /* check parameters */
    if (! NewtRefIsString(a))
    {
        theResult = NewtThrow(kNErrNotAString, a);
    } else if (! NewtRefIsString(b)) {
        theResult = NewtThrow(kNErrNotAString, b);
    } else if (a == b) {
        theResult = kNewtRefTRUE;
    } else {    
        aString = NewtRefToString(a);
        bString = NewtRefToString(b);
        
        if (strcasecmp(aString, bString) == 0)
        {
            theResult = kNewtRefTRUE;
        }
    }
    
    return theResult;
}

/*------------------------------------------------------------------------*/
/**
 * Compare two strings, returning an integer representing the result of the
 * comparison. The comparison is case sensitive.
 *
 * @param rcvr	self (ignored).
 * @param a		the first string to consider.
 * @param b		the second string to consider.
 * @return an integer representing the result of the comparison (a < b -> < 0,
 *         a = b -> 0, a > b -> > 0)
 */

newtRef NsStrExactCompare(newtRefArg rcvr, newtRefArg a, newtRefArg b)
{
    char* aString;
    char* bString;
    newtRefVar theResult;
    
    (void) rcvr;
    
    /* check parameters */
    if (! NewtRefIsString(a))
    {
        theResult = NewtThrow(kNErrNotAString, a);
    } else if (! NewtRefIsString(b)) {
        theResult = NewtThrow(kNErrNotAString, b);
    } else if (a == b) {
        theResult = NewtMakeInteger(0);
    } else {    
        aString = NewtRefToString(a);
        bString = NewtRefToString(b);
        
        // The difference of the first UTF-16 code units that differ, as on
        // Newton OS (StrExactCompare("abc", "ABC") is 32); when one string
        // starts the other, the difference of their lengths. strcmp only
        // promises the sign (an instrumented libc answers 1).
        const uint8_t * p = (const uint8_t *)aString, * q = (const uint8_t *)bString;
        uint32_t na = (uint32_t)strlen(aString), nb = (uint32_t)strlen(bString), i = 0, j = 0;
        uint32_t la = 0, lb = 0;	// the second half of a pair, still to compare
        theResult = kNewtRefUnbind;
        while (theResult == kNewtRefUnbind)
        {
            bool endA = i >= na && la == 0, endB = j >= nb && lb == 0;
            if (endA || endB)
            {
                theResult = NewtMakeInteger((int64_t)NewtStrUnitCount(aString, na) - (int64_t)NewtStrUnitCount(bString, nb));
                break;
            }
            uint32_t ca, cb;
            if (la) { ca = la; la = 0; } else i += NewtUtf8NextUnits(p + i, na - i, &ca, &la);
            if (lb) { cb = lb; lb = 0; } else j += NewtUtf8NextUnits(q + j, nb - j, &cb, &lb);
            if (ca != cb) theResult = NewtMakeInteger((int64_t)ca - (int64_t)cb);
        }
    }
    
    return theResult;
}


/*------------------------------------------------------------------------*/
/** 文字列の前半部が部分文字列と一致するかチェックする
 *
 * @param rcvr		[in] レシーバ
 * @param str		[in] 文字列
 * @param sub		[in] 部分文字列
 *
 * @retval			TRUE	前半部が部分文字列と一致する
 * @retval			NIL		前半部が部分文字列と一致しない
 */

newtRef NsBeginsWith(newtRefArg rcvr, newtRefArg str, newtRefArg sub)
{
    bool	result;
    
    if (! NewtRefIsString(str))
        return NewtThrow(kNErrNotAString, str);
    
    if (! NewtRefIsString(sub))
        return NewtThrow(kNErrNotAString, sub);
    
    result = NewtBeginsWith(NewtRefToString(str), NewtRefToString(sub));
    
    return NewtMakeBoolean(result);
}


/*------------------------------------------------------------------------*/
/** 文字列の最後尾が部分文字列と一致するかチェックする
 *
 * @param rcvr		[in] レシーバ
 * @param str		[in] 文字列
 * @param sub		[in] 部分文字列
 *
 * @retval			TRUE	最後尾が部分文字列と一致する
 * @retval			NIL		最後尾が部分文字列と一致しない
 */

newtRef NsEndsWith(newtRefArg rcvr, newtRefArg str, newtRefArg sub)
{
    bool	result;
    
    if (! NewtRefIsString(str))
        return NewtThrow(kNErrNotAString, str);
    
    if (! NewtRefIsString(sub))
        return NewtThrow(kNErrNotAString, sub);
    
    result = NewtEndsWith(NewtRefToString(str), NewtRefToString(sub));
    
    return NewtMakeBoolean(result);
}


#if 0
#pragma mark -
#endif
/*------------------------------------------------------------------------*/
// Strings as byte buffers.
//
// Newton OS keeps a string as UTF-16BE code units followed by a two-byte
// null, and scripts use that layout: Length is the byte count, ExtractWord
// reads a character, StuffLong writes two, SetClass turns bytes into a
// string. NEWT keeps strings as UTF-8, so these functions give and take the
// Newton OS bytes and convert. A null character inside a string is kept as
// the two bytes C0 80, so that the C string still ends at the real end, and
// each surrogate (of a pair or alone) in its own three-byte form.
//
// The last code unit of a byte buffer is the terminator's place: Newton OS
// counts a string's characters as (bytes / 2) - 1 whatever it holds, so a
// buffer becomes the units before it.

// The next UTF-16 unit of the UTF-8 text at s (n bytes left), and how many
// bytes it used. A four-byte sequence gives two units; *second gets the low
// surrogate (0 otherwise). Bytes that are not UTF-8 stand for themselves.
uint32_t NewtUtf8NextUnits(const uint8_t * s, uint32_t n, uint32_t * unit, uint32_t * second)
{
    uint32_t c = s[0];
    *second = 0;
    *unit = c;
    if (c < 0xC0 || c > 0xF7 || n < 2 || (s[1] & 0xC0) != 0x80) return 1;
    if (c < 0xE0) { *unit = ((c & 0x1F) << 6) | (s[1] & 0x3F); return 2; }
    if (n < 3 || (s[2] & 0xC0) != 0x80) return 1;
    if (c < 0xF0) { *unit = ((c & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) | (s[2] & 0x3F); return 3; }
    if (n < 4 || (s[3] & 0xC0) != 0x80) return 1;
    uint32_t cp = ((c & 0x07) << 18) | ((uint32_t)(s[1] & 0x3F) << 12) | ((uint32_t)(s[2] & 0x3F) << 6) | (s[3] & 0x3F);
    if (cp < 0x10000 || cp > 0x10FFFF) return 1;
    cp -= 0x10000;
    *unit = 0xD800 + (cp >> 10);
    *second = 0xDC00 + (cp & 0x3FF);
    return 4;
}


/** The string's bytes as Newton OS stores them, in a buffer the caller
 * frees; *length gets their count (NewtStrBytesLength). */
uint8_t * NewtStrBytesCopy(newtRefArg str, uint32_t * length)
{
    const uint8_t * s = (const uint8_t *)NewtRefToString(str);
    uint32_t n = (uint32_t)strlen((const char *)s), k = 0;
    uint8_t * out = malloc((size_t)n * 2 + 2);

    if (out == NULL) { *length = 0; return NULL; }

    for (uint32_t i = 0; i < n; )
    {
        uint32_t u, low;
        i += NewtUtf8NextUnits(s + i, n - i, &u, &low);
        out[k++] = (uint8_t)(u >> 8); out[k++] = (uint8_t)u;
        if (low) { out[k++] = (uint8_t)(low >> 8); out[k++] = (uint8_t)low; }
    }

    out[k++] = 0; out[k++] = 0;
    *length = k;
    return out;
}

// The UTF-8 form of Newton OS string bytes (a terminated C string the caller
// frees); *n gets its length.
static char * NewtStrUtf8FromBytes(const uint8_t * b, uint32_t length, uint32_t * n)
{
    uint32_t units = length / 2;
    char * out = malloc((size_t)units * 3 + 1);
    uint32_t k = 0;

    if (out == NULL) return NULL;

    // the last unit is the terminator's place
    for (uint32_t i = 0; i + 1 < units; i++)
    {
        uint32_t u = (uint32_t)b[i * 2] << 8 | b[i * 2 + 1];

        // each unit its own sequence: a surrogate pair is two three-byte
        // halves, so that equal units are equal bytes (see below)
        if (u == 0)
        {
            out[k++] = (char)0xC0; out[k++] = (char)0x80;
        }
        else if (u < 0x80)
            out[k++] = (char)u;
        else if (u < 0x800)
        {
            out[k++] = (char)(0xC0 | (u >> 6));
            out[k++] = (char)(0x80 | (u & 0x3F));
        }
        else
        {
            out[k++] = (char)(0xE0 | (u >> 12));
            out[k++] = (char)(0x80 | ((u >> 6) & 0x3F));
            out[k++] = (char)(0x80 | (u & 0x3F));
        }
    }

    out[k] = 0;
    *n = k;
    return out;
}

/** Replaces the string's characters with those that Newton OS string bytes
 * hold. */
void NewtStrSetBytes(newtRefArg str, const uint8_t * bytes, uint32_t length)
{
    uint32_t n;
    char * utf8 = NewtStrUtf8FromBytes(bytes, length, &n);

    if (utf8 == NULL) { NewtThrow0(kNErrOutOfObjectMemory); return; }
    NewtStringSetLength(str, n);
    memcpy(NewtRefToString(str), utf8, n + 1);
    free(utf8);
}

/** A new string of class klass from Newton OS string bytes. */
newtRef NewtStrFromBytes(newtRefArg klass, const uint8_t * bytes, uint32_t length)
{
    uint32_t n;
    char * utf8 = NewtStrUtf8FromBytes(bytes, length, &n);
    newtRefVar r;

    if (utf8 == NULL) return NewtThrow0(kNErrOutOfObjectMemory);
    r = NewtMakeBinary(klass, (uint8_t *)utf8, n + 1, false);
    free(utf8);
    return r;
}


#if 0
#pragma mark -
#endif
/*------------------------------------------------------------------------*/
// character indexes count UTF-16 code units.
//
// Newton OS counts a string's characters in UTF-16 code units: StrLen, s[i],
// SubStr, StrPos, StrMunger and every offset a text view gives or takes. NEWT
// keeps the characters as UTF-8, so these helpers translate. Each unit is one
// UTF-8 sequence of one to three bytes (a null character is C0 80, a
// surrogate its three-byte form), so equal units are equal bytes and string
// comparisons agree. Four-byte UTF-8 from outside (C strings) is two units;
// an index between them falls inside the sequence, and copies and edits there
// split it into two three-byte surrogates. A byte that is not UTF-8 counts as
// one unit. ASCII text, where a unit is a byte, is passed over a word at a
// time.

// The number of ASCII bytes at the start of s (at most n).
static uint32_t NewtStrAsciiRun(const uint8_t * s, uint32_t n)
{
    uint32_t i = 0;

    while (i + 8 <= n)
    {
        uint64_t w;
        memcpy(&w, s + i, 8);
        if (w & 0x8080808080808080ULL) break;
        i += 8;
    }

    while (i < n && s[i] < 0x80) i++;
    return i;
}

/** The number of UTF-16 code units in the first n bytes of the UTF-8 text s. */
uint32_t NewtStrUnitCount(const char * s, uint32_t n)
{
    const uint8_t * u = (const uint8_t *)s;
    uint32_t i = NewtStrAsciiRun(u, n), units = i;

    while (i < n)
    {
        uint32_t c, low;
        i += NewtUtf8NextUnits(u + i, n - i, &c, &low);
        units += low ? 2 : 1;
    }

    return units;
}

/** The string's length in UTF-16 code units (StrLen). */
uint32_t NewtStrUnitLength(newtRefArg str)
{
    const char * s = NewtRefToString(str);
    return NewtStrUnitCount(s, (uint32_t)strlen(s));
}

/** The byte offset in the UTF-8 text s (n bytes) of code unit index unit;
 * n past the end. *mid (when given) is set when the unit is the second half
 * of a four-byte sequence, whose start the offset then is. */
uint32_t NewtStrUnitToByte(const char * s, uint32_t n, uint32_t unit, bool * mid)
{
    const uint8_t * u = (const uint8_t *)s;
    uint32_t i = NewtStrAsciiRun(u, unit < n ? unit : n), at = i;

    if (mid) *mid = false;

    while (at < unit && i < n)
    {
        uint32_t c, low, k = NewtUtf8NextUnits(u + i, n - i, &c, &low);

        if (low && at + 1 == unit)
        {
            if (mid) *mid = true;
            return i;
        }

        at += low ? 2 : 1;
        i += k;
    }

    return i;
}

/** The code unit index of byte offset byte in the UTF-8 text s (n bytes); an
 * offset inside a sequence counts the sequence's units before it. */
uint32_t NewtStrByteToUnit(const char * s, uint32_t n, uint32_t byte)
{
    const uint8_t * u = (const uint8_t *)s;
    uint32_t i, units;

    if (byte > n) byte = n;
    i = units = NewtStrAsciiRun(u, byte);

    while (i < byte)
    {
        uint32_t c, low, k = NewtUtf8NextUnits(u + i, n - i, &c, &low);
        if (i + k > byte) break;
        units += low ? 2 : 1;
        i += k;
    }

    return units;
}

/** The code unit at index unit of the UTF-8 text s (n bytes); false past the
 * end. */
bool NewtStrUnitAt(const char * s, uint32_t n, uint32_t unit, uint32_t * value)
{
    bool mid;
    uint32_t i = NewtStrUnitToByte(s, n, unit, &mid), c, low;

    if (i >= n) return false;
    NewtUtf8NextUnits((const uint8_t *)s + i, n - i, &c, &low);
    *value = mid ? low : c;
    return true;
}

/** Writes the UTF-8 form of character c to out (one to six bytes; a null
 * character is C0 80, one beyond U+FFFF its two surrogates) and returns its
 * length. */
uint32_t NewtStrEncodeChar(uint32_t c, char * out)
{
    if (c == 0) { out[0] = (char)0xC0; out[1] = (char)0x80; return 2; }
    if (c < 0x80) { out[0] = (char)c; return 1; }
    if (c < 0x800) { out[0] = (char)(0xC0 | (c >> 6)); out[1] = (char)(0x80 | (c & 0x3F)); return 2; }
    if (c < 0x10000 || c > 0x10FFFF)
    {
        c &= 0xFFFF;
        out[0] = (char)(0xE0 | (c >> 12)); out[1] = (char)(0x80 | ((c >> 6) & 0x3F)); out[2] = (char)(0x80 | (c & 0x3F));
        return 3;
    }
    // beyond U+FFFF: its two surrogates, three bytes each
    c -= 0x10000;
    return NewtStrEncodeChar(0xD800 + (c >> 10), out) + NewtStrEncodeChar(0xDC00 + (c & 0x3FF), out + 3);
}

/** Appends to out the UTF-8 of code units [from, to) of the UTF-8 text s (n
 * bytes), splitting a four-byte sequence cut by either end; returns the
 * number of bytes written (at most the bytes of the range and 4). */
uint32_t NewtStrUnitsCopyTo(const char * s, uint32_t n, uint32_t from, uint32_t to, char * out)
{
    bool m0, m1;
    uint32_t a, b, k = 0, c, low;

    if (from >= to) return 0;
    a = NewtStrUnitToByte(s, n, from, &m0);
    b = NewtStrUnitToByte(s, n, to, &m1);
    if (a >= n) return 0;

    if (m0)
    {   // the range starts with the second half of a pair
        NewtUtf8NextUnits((const uint8_t *)s + a, n - a, &c, &low);
        k += NewtStrEncodeChar(low, out + k);
        if (m1 && b == a) return k;
        a += 4;
    }

    if (b > a)
    {
        memcpy(out + k, s + a, b - a);
        k += b - a;
    }

    if (m1 && b < n)
    {   // and ends with the first half of one
        NewtUtf8NextUnits((const uint8_t *)s + b, n - b, &c, &low);
        k += NewtStrEncodeChar(c, out + k);
    }

    return k;
}

/** A new string of class klass holding code units [from, to) of str. */
newtRef NewtStrSubUnits(newtRefArg str, uint32_t from, uint32_t to, newtRefArg klass)
{
    const char * s = NewtRefToString(str);
    uint32_t n = (uint32_t)strlen(s), k;
    char * buf = malloc((size_t)n + 8);
    newtRefVar r;

    if (buf == NULL) return NewtThrow0(kNErrOutOfObjectMemory);
    k = NewtStrUnitsCopyTo(s, n, from, to, buf);
    buf[k] = 0;
    r = NewtMakeBinary(klass, (uint8_t *)buf, k + 1, false);
    free(buf);
    return r;
}

/** Replaces code units [start, start + count) of str, in place, with the
 * UTF-8 text ins (insLength bytes); the range is cut to the string. */
newtRef NewtStrSpliceUnits(newtRefArg str, uint32_t start, uint32_t count, const char * ins, uint32_t insLength)
{
    const char * s = NewtRefToString(str);
    uint32_t n = (uint32_t)strlen(s), units = NewtStrUnitCount(s, n), k;
    char * buf;

    if (start > units) start = units;
    if (count > units - start) count = units - start;

    buf = malloc((size_t)n + insLength + 16);
    if (buf == NULL) return NewtThrow0(kNErrOutOfObjectMemory);

    k = NewtStrUnitsCopyTo(s, n, 0, start, buf);
    if (insLength) memcpy(buf + k, ins, insLength);
    k += insLength;
    k += NewtStrUnitsCopyTo(s, n, start + count, units, buf + k);

    NewtStringSetLength(str, k);
    memcpy(NewtRefToString(str), buf, k);
    NewtRefToString(str)[k] = 0;
    free(buf);
    return str;
}

/** The string's length in bytes as Newton OS stores it: two per UTF-16
 * code unit, and two for the terminator. */
uint32_t NewtStrBytesLength(newtRefArg str)
{
    return (NewtStrUnitLength(str) + 1) * 2;
}


// A few of a string's Newton OS bytes at a time.
//
// ExtractByte, StuffByte and the like address a string's bytes as Newton OS
// keeps them (UTF-16BE code units). Scripts call them in loops over a whole
// string, and converting the whole string on every call made such a loop
// quadratic: a package that clears a 28 KB string a byte at a time took
// seconds. So the code unit a byte falls in is found from a cursor kept for
// the last two strings read or written this way: a copy of the text, its
// unit count and where one unit starts. A string uses the cursor whose copy
// holds the same text (where units start depends on the text alone), so a
// cursor is never out of date. A write re-encodes only the units it
// changes, in place.

typedef struct
{
    char *		text;		// copy of the UTF-8 text, terminated
    uint32_t	n;			// its length in bytes
    uint32_t	room;		// bytes allocated for text
    uint32_t	units;		// its code units
    uint32_t	unit;		// the cursor: code unit `unit` starts at byte `at`
    uint32_t	at;
    bool		canonical;	// each unit is its own shortest sequence
} NewtStrCursor;

static NewtStrCursor	gStrCursors[2];
static int				gStrCursorNext;

// Makes c's copy room for n bytes and a terminator.
static bool NewtStrCursorRoom(NewtStrCursor * c, uint32_t n)
{
    if (c->room < n + 1)
    {
        char * t = realloc(c->text, (size_t)n + 1);
        if (t == NULL) return false;
        c->text = t;
        c->room = n + 1;
    }

    return true;
}

// The cursor for the UTF-8 text s (n bytes); NULL without memory.
static NewtStrCursor * NewtStrCursorFor(const char * s, uint32_t n)
{
    NewtStrCursor * c;
    const uint8_t * u = (const uint8_t *)s;
    uint32_t i, units;
    bool canonical = true;
    int k;

    for (k = 0; k < 2; k++)
    {
        c = &gStrCursors[k];

        if (c->text && c->n == n && memcmp(c->text, s, n) == 0)
        {
            gStrCursorNext = k ^ 1;
            return c;
        }
    }

    c = &gStrCursors[gStrCursorNext];
    if (! NewtStrCursorRoom(c, n)) return NULL;
    gStrCursorNext ^= 1;
    memcpy(c->text, s, n);
    c->text[n] = 0;
    c->n = n;

    i = units = NewtStrAsciiRun(u, n);

    while (i < n)
    {
        uint32_t v, low, len = NewtUtf8NextUnits(u + i, n - i, &v, &low);

        if (canonical)
        {
            char e[6];
            if (low || NewtStrEncodeChar(v, e) != len || memcmp(e, u + i, len) != 0) canonical = false;
        }

        units += low ? 2 : 1;
        i += len;
    }

    c->units = units;
    c->unit = c->at = 0;
    c->canonical = canonical;
    return c;
}

// The code unit at index unit (below c->units) of c's text; *at (when
// given) gets the byte its sequence starts at.
static uint32_t NewtStrCursorUnit(NewtStrCursor * c, uint32_t unit, uint32_t * at)
{
    const uint8_t * u = (const uint8_t *)c->text;
    uint32_t v, low;

    if (unit < c->unit) c->unit = c->at = 0;

    if (c->unit < unit)
    {   // ASCII is a unit a byte
        uint32_t ascii = NewtStrAsciiRun(u + c->at, unit - c->unit);
        c->unit += ascii;
        c->at += ascii;
    }

    while (c->unit < unit)
    {
        uint32_t len = NewtUtf8NextUnits(u + c->at, c->n - c->at, &v, &low);

        if (low && c->unit + 1 == unit)
        {   // the second half of a four-byte sequence
            if (at) *at = c->at;
            return low;
        }

        c->unit += low ? 2 : 1;
        c->at += len;
    }

    if (at) *at = c->at;
    NewtUtf8NextUnits(u + c->at, c->n - c->at, &v, &low);
    return v;
}

/** Copies count of the string's Newton OS bytes (two per code unit and two
 * for the terminator, see NewtStrBytesCopy) from offset at to out; false
 * when they are not all within them. */
bool NewtStrBytesRead(newtRefArg str, int64_t at, uint32_t count, uint8_t * out)
{
    const char * s = NewtRefToString(str);
    uint32_t n = (uint32_t)strlen(s);
    NewtStrCursor * c = NewtStrCursorFor(s, n);

    if (c == NULL)
    {   // no memory for a cursor: the whole string's bytes
        uint32_t length;
        uint8_t * bytes = NewtStrBytesCopy(str, &length);
        bool ok = bytes && at >= 0 && at + count <= length;
        if (ok) memcpy(out, bytes + at, count);
        free(bytes);
        return ok;
    }

    if (at < 0 || at + count > ((int64_t)c->units + 1) * 2) return false;

    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t b = (uint32_t)at + i, unit = b / 2;
        uint32_t v = unit < c->units ? NewtStrCursorUnit(c, unit, NULL) : 0;

        out[i] = (b & 1) ? (uint8_t)v : (uint8_t)(v >> 8);
    }

    return true;
}

/** Writes count Newton OS bytes into the string from offset at (see
 * NewtStrBytesRead): the code units they fall in become the characters
 * they make; bytes in the terminator's place are not kept, as when the
 * whole string is set (NewtStrSetBytes). False when they are not all
 * within the string's bytes. */
bool NewtStrBytesWrite(newtRefArg str, int64_t at, uint32_t count, const uint8_t * in)
{
    const char * s = NewtRefToString(str);
    uint32_t n = (uint32_t)strlen(s);
    NewtStrCursor * c = NewtStrCursorFor(s, n);

    if (c == NULL || ! c->canonical)
    {   // the whole string, which makes each unit its own shortest sequence
        uint32_t length;
        uint8_t * bytes = NewtStrBytesCopy(str, &length);
        bool ok = bytes && at >= 0 && at + count <= length;
        if (bytes == NULL) NewtThrow0(kNErrOutOfObjectMemory);
        if (ok) { memcpy(bytes + at, in, count); NewtStrSetBytes(str, bytes, length); }
        free(bytes);
        return ok;
    }

    if (at < 0 || at + count > ((int64_t)c->units + 1) * 2) return false;
    if (count == 0) return true;

    for (uint32_t unit = (uint32_t)at / 2; unit <= ((uint32_t)at + count - 1) / 2 && unit < c->units; unit++)
    {
        uint32_t pos, v = NewtStrCursorUnit(c, unit, &pos), w = v;
        uint32_t b, len, elen;
        char e[6], * d;

        for (b = unit * 2; b < unit * 2 + 2; b++)
        {
            if (b < at || b >= at + count) continue;
            w = (b & 1) ? ((w & 0xFF00) | in[b - at]) : ((w & 0x00FF) | (uint32_t)in[b - at] << 8);
        }

        if (w == v) continue;

        // a canonical text has one sequence per unit, of the length its encoding gives
        len = NewtStrEncodeChar(v, e);
        elen = NewtStrEncodeChar(w, e);

        if (! NewtStrCursorRoom(c, c->n - len + elen))
        {
            NewtThrow0(kNErrOutOfObjectMemory);
            return true;
        }

        if (elen > len) NewtStringSetLength(str, c->n - len + elen);
        d = NewtRefToString(str);
        if (elen != len) memmove(d + pos + elen, d + pos + len, c->n - pos - len);
        memcpy(d + pos, e, elen);
        if (elen < len) { NewtStringSetLength(str, c->n - len + elen); d = NewtRefToString(str); }
        d[c->n - len + elen] = 0;

        // the copy the same way: the cursor (at or before this unit) stays right
        if (elen != len) memmove(c->text + pos + elen, c->text + pos + len, c->n - pos - len);
        memcpy(c->text + pos, e, elen);
        c->n = c->n - len + elen;
        c->text[c->n] = 0;
    }

    return true;
}

/** A new string of class klass from UTF-16BE text as packages and NSOF keep
 * it: a final null unit is the terminator (and is dropped); without one the
 * text runs to the end. */
newtRef NewtStrFromUTF16(newtRefArg klass, const uint8_t * bytes, uint32_t length)
{
    length &= ~1u;

    if (length >= 2 && bytes[length - 2] == 0 && bytes[length - 1] == 0)
        return NewtStrFromBytes(klass, bytes, length);
    else
    {
        uint8_t * copy = malloc((size_t)length + 2);
        newtRefVar r;

        if (copy == NULL) return NewtThrow0(kNErrOutOfObjectMemory);
        memcpy(copy, bytes, length);
        copy[length] = copy[length + 1] = 0;
        r = NewtStrFromBytes(klass, copy, length + 2);
        free(copy);
        return r;
    }
}
