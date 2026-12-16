/*------------------------------------------------------------------------*/
/**
 * @file	NewtGC.h
 * @brief   ガベージコレクション
 *
 * @author  M.Nukui
 * @date	2003-11-07
 *
 * Copyright (C) 2003-2004 M.Nukui All rights reserved.
 */


#ifndef	NEWTGC_H
#define	NEWTGC_H

/* ヘッダファイル */
#include "NewtMem.h"


/* マクロ */
#define NewtGCHint(r, hint)									///< GC を効率良く行うためのヒントを与える


/* 型 */

/// where a native's GC roots start (NewtGCNativeEnter).
typedef struct {
    uint32_t	sp;			///< the root stack's depth when the native started
    bool		autoRoot;	///< whether the caller's allocations were rooted
} newtGCMark;


/* 関数プロトタイプ */

#ifdef __cplusplus
extern "C" {
#endif


void		NewtCheckGC(newtPool pool, size_t size);
newtObjRef	NewtObjChainAlloc(newtPool pool, size_t size, size_t dataSize);
void		NewtPoolRelease(newtPool pool);

void		NewtGC(void);

newtRef		NsGC(newtRefArg rcvr);

// GC roots of the native functions that are running (NewtGC.c).
newtGCMark	NewtGCNativeEnter(void);
void		NewtGCNativeLeave(newtGCMark mark, newtRefArg result);
bool		NewtGCAutoRootOff(void);
void		NewtGCAutoRootRestore(bool autoRoot, newtRefArg result);
void		NewtGCRoot(newtRefArg r);
void		NewtGCRootRefs(const newtRef * refs, uint32_t n);
uint32_t	NewtGCRootDepth(void);
void		NewtGCRootsTrim(uint32_t depth);
bool		NewtGCDue(int32_t slack);
void		NewtGCAddWritableLiteral(newtObjRef obj);


#ifdef __cplusplus
}
#endif


#endif /* NEWTGC_H */
