/*------------------------------------------------------------------------*/
/**
 * @file	NewtGC.c
 * @brief   ガベージコレクション
 *
 * @author  M.Nukui
 * @date	2003-11-07
 *
 * Copyright (C) 2003-2004 M.Nukui All rights reserved.
 */


/* ヘッダファイル */
#ifdef HAVE_MEMORY_H
#include <memory.h>
#else
#include <string.h>
#endif


#include "NewtGC.h"
#include "NewtObj.h"
#include "NewtMem.h"
#include "NewtEnv.h"
#include "NewtVM.h"
#include "NewtIO.h"
#include "NewtPrint.h"


/* 関数プロトタイプ */
static void		NewtPoolSnap(const char * title, newtPool pool, int32_t usesize);

static void		NewtObjChain(newtObjRef * objp, newtObjRef obj);
static void		NewtPoolChain(newtPool pool, newtObjRef obj, bool literal);
static void		NewtObjFree(newtPool pool, newtObjRef obj);
static void		NewtObjChainFree(newtPool pool, newtObjRef * objp);

#if 0
static void		NewtPoolMarkClean(newtPool pool);
#endif

static void		NewtPoolSweep(newtPool pool, bool mark);

static void		NewtGCRefMark(newtRefArg r, bool mark);
static void		NewtGCRegMark(vm_reg_t * reg, bool mark);
static void		NewtGCStackMark(vm_env_t * env, bool mark);
static void		NewtGCMark(vm_env_t * env, bool mark);


/* The roots of the native functions that are running.
 *
 * A native's arguments come off the VM stack before it runs, and the objects
 * it makes live only in its C variables. Neither is reachable from the VM,
 * so a collection during a callback (a NewtonScript function or method the
 * native calls) freed them while the native still used them. While a native
 * runs, these are roots:
 *   - its arguments, receiver and function (NewtGCRootRefs, NewtGCRoot);
 *   - every object made while its own C code is what runs ("auto" rooting;
 *     it is off while NewtonScript code runs in NVMLoop);
 *   - the result of each callback and of each native it calls;
 *   - whatever it roots itself with NewtGCRoot.
 * They stay roots until the native returns (NewtGCNativeLeave). A reference
 * the native reads out of another object is safe only while that object
 * still holds it: a callback can take it out. Collections happen only
 * between instructions in NVMLoop and when an evaluation starts, so a native
 * that calls nothing back is never interrupted by one.
 */
static newtRef *	gc_roots = NULL;		///< the root stack
static uint32_t		gc_rootsp = 0;			///< its depth
static uint32_t		gc_rootsmax = 0;		///< its capacity
static bool			gc_rootsauto = false;	///< objects made now are roots

/* Writable literals (NewtMakeWritableLiteral): arrays and frames among
 * the literals, which are never collected, whose slots a script may set to
 * objects that are not literals. Literals are not marked through, so these
 * are roots. */
static newtObjRef *	gc_wlits = NULL;
static uint32_t		gc_wlitn = 0;
static uint32_t		gc_wlitmax = 0;
static int32_t		gc_usedafter = 0;	// In use after the last collection (NewtGCDue)


#if 0
#pragma mark -
#endif
/*------------------------------------------------------------------------*/
/** メモリプールのスナップショットを出力する
 *
 * @param title		[in] タイトル
 * @param pool		[in] メモリプール
 * @param usesize	[in] GC前の使用サイズ
 *
 * @return			なし
 */

void NewtPoolSnap(const char * title, newtPool pool, int32_t usesize)
{
    NewtDebugMsg(title, "mem = %d(%d)\n", pool->usesize, pool->usesize - usesize);
}


#if 0
#pragma mark -
#endif
/*------------------------------------------------------------------------*/
/** オブジェクトデータをチェインする
 *
 * @param objp		[in] チェインされるオブジェクトデータへのポインタ
 * @param obj		[in] チェインするオブジェクトデータ
 *
 * @return			なし
 *
 * @note			objp の参照先が NULL の場合は obj をセットして返す
 */

void NewtObjChain(newtObjRef * objp, newtObjRef obj)
{
    if (*objp == NULL)
    {
        *objp = obj;
    }
    else
    {
        obj->header.nextp = *objp;
        *objp = obj;
    }
}


/*------------------------------------------------------------------------*/
/** メモリプール内でオブジェクトデータをチェインする
 *
 * @param pool		[in] メモリプール
 * @param obj		[in] チェインするオブジェクトデータ
 * @param literal	[in] リテラルかどうか
 *
 * @return			なし
 */

void NewtPoolChain(newtPool pool, newtObjRef obj, bool literal)
{
    if (obj != NULL && pool != NULL)
    {
        if (literal)
            NewtObjChain(&pool->literal, obj);
        else
            NewtObjChain(&pool->obj, obj);
    }
}


/*------------------------------------------------------------------------*/
/** GCが必要かチェックする
 *
 * @param pool		[in] メモリプール
 * @param size		[in] 追加サイズ
 *
 * @return			なし
 */

void NewtCheckGC(newtPool pool, size_t size)
{
    if (pool->maxspace < pool->usesize + size)
    {
        NEWT_NEEDGC = true;
    }
}


/*------------------------------------------------------------------------*/
/** メモリプール内でオブジェクトメモリを確保してチェインする
 *
 * @param pool		[in] メモリプール
 * @param size		[in] オブジェクトサイズ
 * @param dataSize	[in] データサイズ
 *
 * @return			オブジェクトデータ
 */

newtObjRef NewtObjChainAlloc(newtPool pool, size_t size, size_t dataSize)
{
    newtObjRef	obj;
    
    NewtCheckGC(pool, size + dataSize);
    
    obj = (newtObjRef)NewtMemAlloc(pool, size);
    if (obj == NULL) return NULL;
    
    memset(&obj->header, 0, sizeof(obj->header));
    
    if (0 < dataSize)
    {
        uint8_t *	data;
        
        data = NewtMemAlloc(pool, dataSize);
        
        if (data == NULL)
        {
            NewtMemFree(obj);
            return NULL;
        }
        
        *((uint8_t **)(obj + 1)) = data;
    }
    else
    {
        obj->header.size = 0;
        obj->header.flags = kNewtObjLiteral;
    }
    
    if (pool != NULL)
    {
        NewtPoolChain(pool, obj, dataSize == 0);
        pool->usesize += size + dataSize;
    }
    
    // an object a native's C code makes is a root until the native
    // returns (literals are never collected).
    if (gc_rootsauto && 0 < dataSize)
        NewtGCRoot(NewtMakePointer(obj));
    
    return obj;
}


#if 0
#pragma mark -
#endif
/*------------------------------------------------------------------------*/
/** オブジェクトを解放する
 *
 * @param pool		[in] メモリプール
 * @param obj		[in] オブジェクト
 *
 * @return			なし
 */

void NewtObjFree(newtPool pool, newtObjRef obj)
{
    uint32_t	datasize;
    
    if (NewtObjIsLiteral(obj))
    {
        // As NewtObjMemAlloc counted it (transient literals are freed)
        uint32_t	n = NewtObjSize(obj);
        datasize = NewtAlign(sizeof(newtObj) + (n < sizeof(uint8_t *) ? sizeof(uint8_t *) : n), 8);
    }
    else
    {
        datasize = sizeof(newtObj) + sizeof(uint8_t *);
        datasize += NewtObjCalcDataSize(NewtObjSize(obj));
        
        NewtMemFree(NewtObjData(obj));
    }
    
    NewtMemFree(obj);
    
    if (pool != NULL)
        pool->usesize -= datasize;
}


/*------------------------------------------------------------------------*/
/** オブジェクトデータにチェインされている全てのオブジェクトデータを解放する
 *
 * @param pool		[in] メモリプール
 * @param objp		[i/o]オブジェクトデータへのポインタ
 *
 * @return			なし
 */

void NewtObjChainFree(newtPool pool, newtObjRef * objp)
{
    newtObjRef	nextp;
    newtObjRef	obj;
    
    for (obj = *objp; obj != NULL; obj = nextp)
    {
        nextp = obj->header.nextp;
        NewtObjFree(pool, obj);
    }
    
    *objp = NULL;
}


/*------------------------------------------------------------------------*/
/** メモリプールの解放
 *
 * @param pool		[in] メモリプール
 *
 * @return			なし
 */

void NewtPoolRelease(newtPool pool)
{
    if (pool != NULL)
    {
        int32_t		usesize;
        
        usesize = pool->usesize;
        
        NewtObjChainFree(pool, &pool->obj);
        NewtObjChainFree(pool, &pool->literal);
        
        if (NEWT_DEBUG)
            NewtPoolSnap("RELEASE", pool, usesize);
    }
}


#if 0
#pragma mark -
#endif

#if 0
/*------------------------------------------------------------------------*/
/** オブジェクトのマークをクリアする
 *
 * @param pool		[in] メモリプール
 *
 * @return			なし
 */

void NewtPoolMarkClean(newtPool pool)
{
    if (pool != NULL)
    {
        newtObjRef	nextp;
        newtObjRef	obj;
        newtObjRef *	prevp = &pool->obj;
        int32_t		usesize;
        
        usesize = pool->usesize;
        
        for (obj = pool->obj; obj != NULL; obj = nextp)
        {
            nextp = obj->header.nextp;
            
            if (NewtObjIsLiteral(obj))
            {
                NewtObjChain(&pool->literal, obj);
                *prevp = nextp;
                
                continue;
            }
            
            obj->header.h &= ~ (uint32_t)kNewtObjSweep;
            prevp = &obj->header.nextp;
        }
    }
}

#endif

/*------------------------------------------------------------------------*/
/** メモリプール内のオブジェクトをスウィープ（掃除）する
 *
 * @param pool		[in] メモリプール
 * @param mark		[in] マークフラグ
 *
 * @return			なし
 */

void NewtPoolSweep(newtPool pool, bool mark)
{
    if (pool != NULL)
    {
        newtObjRef	nextp;
        newtObjRef	obj;
        newtObjRef *	prevp = &pool->obj;
        int32_t		usesize;
        
        usesize = pool->usesize;
        
        for (obj = pool->obj; obj != NULL; obj = nextp)
        {
            nextp = obj->header.nextp;
            
            if (NewtObjIsPermanent(obj))
            {
                NewtObjChain(&pool->literal, obj);
                *prevp = nextp;
                
                continue;
            }
            
            if (NewtObjIsSweep(obj, mark))
            {
                *prevp = nextp;
                NewtObjFree(pool, obj);
                
                continue;
            }
            
            prevp = &obj->header.nextp;
        }
        
        if (NEWT_DEBUG)
            NewtPoolSnap("GC", pool, usesize);
    }
    
    // The next collection once a quarter as much again as is in use
    // (at least expandspace) has been allocated. Rounding what is in use up
    // to expandspace left a few bytes of room when little was garbage, so a
    // large heap was marked over and over: a collection every few
    // allocations.
    if (pool != NULL)
    {
        int32_t	room = pool->usesize / 4;

        if (room < pool->expandspace)
            room = pool->expandspace;

        if (pool->maxspace < pool->usesize + room)
            pool->maxspace = pool->usesize + room;
    }
}


/*------------------------------------------------------------------------*/
/** オブジェクトをマークする
 *
 * @param r			[in] オブジェクト
 * @param mark		[in] マークフラグ
 *
 * @return			なし
 */

void NewtGCRefMark(newtRefArg r, bool mark)
{
    if (NewtRefIsPointer(r))
    {
        newtObjRef	obj;
        
        obj = NewtRefToPointer(r);
        
        // Transient literals are marked through (NewtSetTransientLiterals)
        if (! NewtObjIsPermanent(obj) && NewtObjIsSweep(obj, mark))
        {
            if (mark)
                obj->header.flags &= ~ (uint32_t)kNewtObjSweep;
            else
                obj->header.flags |= kNewtObjSweep;
            
            if (NewtObjIsSlotted(obj))
            {
                newtRef *	slots;
                uint32_t	len;
                uint32_t	i;
                
                len = NewtObjSlotsLength(obj);
                slots = NewtObjToSlots(obj);
                
                for (i = 0; i < len; i++)
                {
                    NewtGCRefMark(slots[i], mark);
                }
            }
            
            if (NewtObjIsFrame(obj))
                NewtGCRefMark(obj->as.map, mark);
        }
    }
}


/*------------------------------------------------------------------------*/
/** レジスタ内のオブジェクトをマークする
 *
 * @param reg		[in] レジスタ
 * @param mark		[in] マークフラグ
 *
 * @return			なし
 */

void NewtGCRegMark(vm_reg_t * reg, bool mark)
{
    NewtGCRefMark(reg->func, mark);
    NewtGCRefMark(reg->locals, mark);
    NewtGCRefMark(reg->rcvr, mark);
    NewtGCRefMark(reg->impl, mark);
}


/*------------------------------------------------------------------------*/
/** スタック内のオブジェクトをマークする
 *
 * @param env		[in] 実行環境
 * @param mark		[in] マークフラグ
 *
 * @return			なし
 */

void NewtGCStackMark(vm_env_t * env, bool mark)
{
    newtRef *	stack;
    vm_reg_t *	callstack;
    uint32_t	i;
    
    // Every environment shares the stacks; a saved environment's own
    // pointers go stale when a nested call grows them, so the current ones
    // are used.
    // スタック
    stack = (newtRef *)vm_env.stack.stackp;
    
    for (i = 0; i < env->reg.sp; i++)
    {
        NewtGCRefMark(stack[i], mark);
    }
    
    // 関数呼出しスタック
    callstack = (vm_reg_t *)vm_env.callstack.stackp;
    
    for (i = 0; i < env->callstack.sp; i++)
    {
        NewtGCRegMark(&callstack[i], mark);
    }
    
    // 例外ハンドラ・スタック
    NewtGCRefMark(env->currexcp, mark);

    // The exceptions that running handlers are handling.
    {
        vm_excp_t *	excpstack = (vm_excp_t *)vm_env.excpstack.stackp;

        for (i = 0; i < env->excpstack.sp; i++)
        {
            if (excpstack[i].handling)
                NewtGCRefMark(excpstack[i].excp, mark);
        }
    }
    
    /*
     {
     vm_excp_t *	excpstack;
     vm_excp_t *	excp;
     
     excpstack = (vm_excp_t *)env->excpstack.stackp;
     
     for (i = 0; i < env->excpsp; i++)
     {
     excp = &excpstack[i];
     NewtGCRefMark(excp->sym, mark);
     }
     }
     */
}


/*------------------------------------------------------------------------*/
/** 参照されているオブジェクトをマークする
 *
 * @param env		[in] 実行環境
 * @param mark		[in] マークフラグ
 *
 * @return			なし
 */

void NewtGCMark(vm_env_t * env, bool mark)
{
    NewtGCRefMark(NcGetRoot(), mark);

    // The native function objects made once (NewtObj.c).
    {
        uint32_t		n = 0;
        const newtRef *	roots = NewtNativeFuncRoots(&n);

        for (uint32_t i = 0; i < n; i++)
            NewtGCRefMark(roots[i], mark);
    }

    //    NewtGCRefMark(NSGetGlobals(), mark);
    //    NewtGCRefMark(NSGetGlobalFns(), mark);
    //    NewtGCRefMark(NSGetMagicPointers(), mark);
    
    // レジスタ
    NewtGCRegMark(&env->reg, mark);
    
    // スタック
    NewtGCStackMark(env, mark);
}


/*------------------------------------------------------------------------*/
/** ガベージコレクションの実行
 *
 * @return			なし
 */

void NewtGC(void)
{
    //    NewtPoolMarkClean(NEWT_POOL);
    vm_env_t *	env;
    
    // Mark every environment in the chain. Marking &vm_env each time
    // left the callers of a nested call (Perform, Apply, host callbacks)
    // unmarked, so a collection inside one freed objects they still used.
    for (env = &vm_env; env; env = env->next)
    {
        NewtGCMark(env, NEWT_SWEEP);
    }
    
    // The running natives' roots.
    {
        uint32_t	i;
        
        for (i = 0; i < gc_rootsp; i++)
            NewtGCRefMark(gc_roots[i], NEWT_SWEEP);
    }
    
    // What writable literals hold.
    {
        uint32_t	i, k;
        
        for (k = 0; k < gc_wlitn; k++)
        {
            newtObjRef	obj = gc_wlits[k];
            newtRef *	slots = NewtObjToSlots(obj);
            uint32_t	len = NewtObjSlotsLength(obj);
            
            for (i = 0; i < len; i++)
                NewtGCRefMark(slots[i], NEWT_SWEEP);
            
            if (NewtObjIsFrame(obj))
                NewtGCRefMark(obj->as.map, NEWT_SWEEP);
        }
    }
    
    NewtPoolSweep(NEWT_POOL, NEWT_SWEEP);
    
    NEWT_SWEEP = ! NEWT_SWEEP;
    NEWT_NEEDGC = false;
    gc_usedafter = NEWT_POOL->usesize;
}


/*------------------------------------------------------------------------*/
/** Whether a collection is due before a new top-level run: one is
 * wanted (NEWT_NEEDGC), or more than slack bytes have been allocated since
 * the last. Collecting before every run marked the whole heap each time the
 * host evaluated anything (milliseconds for a large heap); with this, idle
 * evaluations collect only now and then.
 *
 * @param slack		[in] bytes
 *
 * @return			true when NewtGC should run
 */

bool NewtGCDue(int32_t slack)
{
    return NEWT_NEEDGC || NEWT_POOL == NULL || NEWT_POOL->usesize - gc_usedafter > slack;
}


#if 0
#pragma mark -
#endif
/*------------------------------------------------------------------------*/
/** スクリプトから GC　を呼出す（実際には GC を予約するだけ）
 *
 * @param rcvr		[in] レシーバ
 *
 * @return			NIL
 *
 * @note			スクリプトからの呼出し用
 */

newtRef	NsGC(newtRefArg rcvr)
{
    NEWT_NEEDGC = true;
    return kNewtRefNIL;
}


#if 0
#pragma mark -
#endif
/*------------------------------------------------------------------------*/
/** makes an object a GC root until the running native returns
 *
 * @param r			[in] the object (anything else is ignored)
 *
 * @return			なし
 *
 * @note			For a native's C code: a root made when no native runs
 *					would stay for good.
 */

void NewtGCRoot(newtRefArg r)
{
    if (! NewtRefIsPointer(r))
        return;
    
    if (gc_rootsp == gc_rootsmax)
    {
        uint32_t	n = gc_rootsmax ? gc_rootsmax * 2 : 256;
        newtRef *	a = realloc(gc_roots, n * sizeof(newtRef));
        
        if (a == NULL)
            return;
        
        gc_roots = a;
        gc_rootsmax = n;
    }
    
    gc_roots[gc_rootsp++] = r;
}


/*------------------------------------------------------------------------*/
/** makes several objects GC roots (NewtGCRoot)
 *
 * @param refs		[in] the references
 * @param n			[in] how many
 *
 * @return			なし
 */

void NewtGCRootRefs(const newtRef * refs, uint32_t n)
{
    uint32_t	i;
    
    for (i = 0; i < n; i++)
        NewtGCRoot(refs[i]);
}


/*------------------------------------------------------------------------*/
/** the root stack's depth (for tests)
 *
 * @return			the number of roots
 */

uint32_t NewtGCRootDepth(void)
{
    return gc_rootsp;
}


/*------------------------------------------------------------------------*/
/** Drops the roots added since the stack was depth deep
 *
 * @param depth		[in] what NewtGCRootDepth answered
 *
 * @return			なし
 */

void NewtGCRootsTrim(uint32_t depth)
{
    if (depth < gc_rootsp)
        gc_rootsp = depth;
}


/*------------------------------------------------------------------------*/
/** a native starts: what it makes is rooted from now on
 *
 * @return			the mark to give NewtGCNativeLeave
 */

newtGCMark NewtGCNativeEnter(void)
{
    newtGCMark	mark;
    
    mark.sp = gc_rootsp;
    mark.autoRoot = gc_rootsauto;
    gc_rootsauto = true;
    
    return mark;
}


/*------------------------------------------------------------------------*/
/** a native returns: its roots go
 *
 * @param mark		[in] what NewtGCNativeEnter returned
 * @param result	[in] its result, a root of the native that called it
 *					from C, if one did
 *
 * @return			なし
 */

void NewtGCNativeLeave(newtGCMark mark, newtRefArg result)
{
    if (mark.sp < gc_rootsp)
        gc_rootsp = mark.sp;
    
    gc_rootsauto = mark.autoRoot;
    
    if (gc_rootsauto)
        NewtGCRoot(result);
    
    // a deep native (a large file read) leaves a large stack behind
    if (gc_rootsp == 0 && 65536 < gc_rootsmax)
    {
        free(gc_roots);
        gc_roots = NULL;
        gc_rootsmax = 0;
    }
}


/*------------------------------------------------------------------------*/
/** NewtonScript code starts to run (NVMLoop): what it makes is not
 * rooted
 *
 * @return			whether it was
 */

bool NewtGCAutoRootOff(void)
{
    bool	autoRoot = gc_rootsauto;
    
    gc_rootsauto = false;
    
    return autoRoot;
}


/*------------------------------------------------------------------------*/
/** NewtonScript code has run: back to the native that called it
 *
 * @param autoRoot	[in] what NewtGCAutoRootOff returned
 * @param result	[in] the code's result, a root of that native if there
 *					is one
 *
 * @return			なし
 */

void NewtGCAutoRootRestore(bool autoRoot, newtRefArg result)
{
    gc_rootsauto = autoRoot;
    
    if (gc_rootsauto)
        NewtGCRoot(result);
}


/*------------------------------------------------------------------------*/
/** A writable literal array or frame: what it holds is kept
 *
 * @param obj		[in] the object (a literal, so never collected)
 *
 * @return			なし
 */

void NewtGCAddWritableLiteral(newtObjRef obj)
{
    if (gc_wlitn == gc_wlitmax)
    {
        uint32_t		n = gc_wlitmax ? gc_wlitmax * 2 : 256;
        newtObjRef *	a = realloc(gc_wlits, n * sizeof(newtObjRef));
        
        if (a == NULL)
            return;
        
        gc_wlits = a;
        gc_wlitmax = n;
    }
    
    gc_wlits[gc_wlitn++] = obj;
}
