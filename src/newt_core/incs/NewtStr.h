/*------------------------------------------------------------------------*/
/**
 * @file	NewtStr.h
 * @brief   文字列処理
 *
 * @author  M.Nukui
 * @date	2004-01-25
 *
 * Copyright (C) 2003-2004 M.Nukui All rights reserved.
 */


#ifndef	NEWTSTR_H
#define	NEWTSTR_H


/* ヘッダファイル */
#include "NewtType.h"


/* マクロ */
#define	NcChr(r)				NsChr(kNewtRefNIL, r)
#define	NcOrd(r)				NsOrd(kNewtRefNIL, r)
#define	NcStrLen(r)				NsStrLen(kNewtRefNIL, r)

#define	NcSPrintObject(r)		NsSPrintObject(kNewtRefNIL, r)
#define	NcSplit(r, sep)			NsSplit(kNewtRefNIL, r, sep)
#define	NcParamStr(base, array)	NsParamStr(kNewtRefNIL, base, array)


/* 関数プロトタイプ */

#ifdef __cplusplus
extern "C" {
#endif


newtRef NsChr(newtRefArg rcvr, newtRefArg r);
newtRef NsOrd(newtRefArg rcvr, newtRefArg r);
newtRef NsStrLen(newtRefArg rcvr, newtRefArg r);
newtRef NsSubStr(newtRefArg rcvr, newtRefArg r, newtRefArg start, newtRefArg count);
newtRef NsStrEqual(newtRefArg rcvr, newtRefArg a, newtRefArg b);
newtRef NsStrExactCompare(newtRefArg rcvr, newtRefArg a, newtRefArg b);
newtRef NsBeginsWith(newtRefArg rcvr, newtRefArg str, newtRefArg sub);
newtRef NsEndsWith(newtRefArg rcvr, newtRefArg str, newtRefArg sub);

newtRef NsSPrintObject(newtRefArg rcvr, newtRefArg r);
newtRef NsSplit(newtRefArg rcvr, newtRefArg r, newtRefArg sep);
newtRef NsStrPos(newtRefArg rcvr, newtRefArg haystack, newtRefArg needle, newtRefArg start);
newtRef NsParamStr(newtRefArg rcvr, newtRefArg baseString, newtRefArg paramStrArray);
newtRef NsStrReplace(newtRefArg rcvr, newtRefArg string, newtRefArg substr, newtRefArg replacement, newtRefArg count);

// A string's bytes as Newton OS lays them out (UTF-16BE code units and a
// two-byte terminator); NEWT keeps the characters as UTF-8.
uint32_t	NewtStrBytesLength(newtRefArg str);
uint8_t *	NewtStrBytesCopy(newtRefArg str, uint32_t * length);
void		NewtStrSetBytes(newtRefArg str, const uint8_t * bytes, uint32_t length);
newtRef		NewtStrFromBytes(newtRefArg klass, const uint8_t * bytes, uint32_t length);
newtRef		NewtStrFromUTF16(newtRefArg klass, const uint8_t * bytes, uint32_t length);
bool		NewtStrBytesRead(newtRefArg str, int64_t at, uint32_t count, uint8_t * out);
bool		NewtStrBytesWrite(newtRefArg str, int64_t at, uint32_t count, const uint8_t * in);

// character indexes count UTF-16 code units, as on Newton OS (NewtStr.c).
uint32_t	NewtUtf8NextUnits(const uint8_t * s, uint32_t n, uint32_t * unit, uint32_t * second);
uint32_t	NewtStrUnitCount(const char * s, uint32_t n);
uint32_t	NewtStrUnitLength(newtRefArg str);
uint32_t	NewtStrUnitToByte(const char * s, uint32_t n, uint32_t unit, bool * mid);
uint32_t	NewtStrByteToUnit(const char * s, uint32_t n, uint32_t byte);
bool		NewtStrUnitAt(const char * s, uint32_t n, uint32_t unit, uint32_t * value);
uint32_t	NewtStrEncodeChar(uint32_t c, char * out);
uint32_t	NewtStrUnitsCopyTo(const char * s, uint32_t n, uint32_t from, uint32_t to, char * out);
newtRef		NewtStrSubUnits(newtRefArg str, uint32_t from, uint32_t to, newtRefArg klass);
newtRef		NewtStrSpliceUnits(newtRefArg str, uint32_t start, uint32_t count, const char * ins, uint32_t insLength);


#ifdef __cplusplus
}
#endif


#endif /* NEWTSTR_H */
