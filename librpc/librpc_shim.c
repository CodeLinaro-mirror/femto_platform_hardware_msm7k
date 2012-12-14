/*
 * Copyright (c) 2012, The Linux Foundation. All rights reserved.
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *  * Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *  * Redistributions in binary form must reproduce the above
 *    copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials provided
 *    with the distribution.
 *  * Neither the name of The Linux Foundation nor the names of its
 *    contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.

 * THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
 * IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

 * librpc_shim.c
 * The search process for a dynamic symbol/function first searches the
 * current executable and then a linked list of shared libraries. In the
 * case where libc includes an implementation of RPC, then the lookup of
 * dynamic functions may call the libc RPC functions instead of the expected
 * librpc functions leading to unexpected behavior and/or segmentation faults.
 * To short-cut the search process, all dynamic functions in librpc are defined
 * here and should be linked into the final executable as a static library to
 * ensure that the RPC functions in librpc are called and not the libc variants.
 */

#include <dlfcn.h>
#include <rpc/rpc.h>
#include <rpc/clnt.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <rpc/xdr.h>
#include <rpc/svc.h>
#include <rpc/types.h>

/* Macros to simplify the definition of the SHIM functions*/

/**
 * LIBRPC_SHIM_FUNC_NON_VOID_RET() - This macro expands to a SHIM
 * function that has non-void return type.
 *
 * @ret_type: Return type for the SHIM function.
 * @func    : Function to be called in librpc.c file
 * @args    : Argument list to be passed to the called function.
 *
 * This macro expands to a SHIM function that will open the
 * file librpc.so.1 and calls the function whose name matches
 * with the argument "func". The functions that are called by
 * this macro have a return type indicated by the argument ret_type.
 * As it a run time decision on which function gets called the
 * macro is implemented as one that accepts multiple arguments.
*/

#define LIBRPC_SHIM_FUNC_NON_VOID_RET(ret_type, func, args...) \
{ \
    char * error; \
    ret_type ret_val; \
    void *handle; \
    if (!ptr) { \
        handle = dlopen("/usr/lib/librpc.so.1", RTLD_LAZY); \
        if (!handle) { \
            fputs(dlerror(), stderr); \
            exit(1); \
        } \
        ptr = dlsym(handle, func); \
        if ((error = dlerror()) != NULL) { \
            fprintf(stderr, "%s\n", error); \
            exit(1); \
        } \
    } \
    ret_val = ptr(args); \
    return ret_val; \
}

/**
 * LIBRPC_SHIM_FUNC_VOID_RET()-  This macro expands to a SHIM
 * function that has void return type.
 *
 * @func    : Function to be called in librpc.c file
 * @args    : Argument list to be passed to the called function.
 *
 * This macro expands to a SHIM function that will open the
 * file librpc.so.1 and calls the function whose name matches
 * with the argument "func". The functions that are called by
 * this macro have void return type. As it is a run time decision
 * on which function gets called the macro is implemented as the
 * one that accepts multiple arguments.
*/

#define LIBRPC_SHIM_FUNC_VOID_RET(func, args...) \
{ \
    char * error; \
    void * handle; \
    if (!ptr) { \
        handle = dlopen("/usr/lib/librpc.so.1", RTLD_LAZY); \
        if (!handle) { \
            fputs(dlerror(), stderr); \
            exit(1); \
        } \
        ptr = dlsym(handle, func); \
        if ((error = dlerror()) != NULL) { \
            fprintf(stderr, "%s\n", error); \
            exit(1); \
        } \
    } \
    (ptr)(args); \
}

typedef uint32 rpc_uint32;
typedef bool_t rpc_boolean;

CLIENT *clnt_create( char * host, uint32 prog, uint32 vers, char * proto)
{
    static CLIENT* (*ptr) (char * host, uint32 prog, uint32 vers, char * proto) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(CLIENT*, "clnt_create", host, prog, vers, proto)
}

typedef enum clnt_stat enum_clnt_stat;
enum clnt_stat clnt_call(CLIENT* client, u_long proc, xdrproc_t xdr_args, caddr_t args_ptr,xdrproc_t xdr_results,caddr_t rets_ptr,struct timeval timeout)
{
    static enum clnt_stat (*ptr) (CLIENT* client, u_long proc, xdrproc_t xdr_args, caddr_t args_ptr,xdrproc_t xdr_results,caddr_t rets_ptr,struct timeval timeout) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(enum_clnt_stat, "clnt_call", client, proc, xdr_args, args_ptr, xdr_results, rets_ptr, timeout)
}

int clnt_register_reset_notification_cb(CLIENT *client, clnt_reset_notif_cb cb)
{
    static int(*ptr) (CLIENT *client, clnt_reset_notif_cb cb) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(int,"clnt_register_reset_notification_cb", client, cb)
}
clnt_reset_notif_cb clnt_unregister_reset_notification_cb(CLIENT *client)
{
    static clnt_reset_notif_cb(*ptr) (CLIENT *client) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(clnt_reset_notif_cb,"clnt_unregister_reset_notification_cb", client)
}

void svc_destroy(SVCXPRT *xprt)
{
    static void(*ptr) (SVCXPRT *xprt) = NULL;
    LIBRPC_SHIM_FUNC_VOID_RET("svc_destroy", xprt)
}

bool_t svc_freeargs (SVCXPRT * xprt, xdrproc_t xdr_args, caddr_t args_ptr)
{
    static bool_t (*ptr) (SVCXPRT * xprt, xdrproc_t xdr_args, caddr_t args_ptr) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t,"svc_freeargs", xprt, xdr_args, args_ptr)
}

bool_t svc_getargs(SVCXPRT *xprt, xdrproc_t xdr_args, caddr_t args_ptr)
{
    static bool_t (*ptr) (SVCXPRT *xprt, xdrproc_t xdr_args, caddr_t args_ptr) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t,"svc_getargs", xprt, xdr_args, args_ptr)
}

bool_t svc_register (SVCXPRT *xprt, rpcprog_t prog, rpcvers_t vers, __dispatch_fn_t dispatch, rpcprot_t protocol)
{
    static bool_t (*ptr) (SVCXPRT *xprt, rpcprog_t prog, rpcvers_t vers, __dispatch_fn_t dispatch, rpcprot_t protocol) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t,"svc_register", xprt, prog, vers, dispatch, protocol)
}

int svc_register_reset_notification_cb(SVCXPRT *xprt, svc_reset_notif_cb cb)
{
    static int (*ptr) (SVCXPRT *xprt, svc_reset_notif_cb cb) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(int,"svc_register_reset_notification_cb", xprt,cb)
}
bool_t svc_sendreply (SVCXPRT *xprt, xdrproc_t xdr_results, caddr_t xdr_location)
{
    static bool_t (*ptr) (SVCXPRT *xprt, xdrproc_t xdr_results, caddr_t xdr_location) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t ,"svc_sendreply", xprt, xdr_results, xdr_location)
}

void svc_unregister (SVCXPRT *xprt, rpcprog_t prog, rpcvers_t vers)
{
    static void (*ptr) (SVCXPRT *xprt, rpcprog_t prog, rpcvers_t vers) = NULL;
    LIBRPC_SHIM_FUNC_VOID_RET("svc_unregister", xprt, prog, vers)
}

void svcerr_decode (SVCXPRT *xprt)
{
    static void (*ptr) (SVCXPRT *xprt) = NULL;
    LIBRPC_SHIM_FUNC_VOID_RET("svcerr_decode", xprt)
}

void svcerr_noproc(SVCXPRT *xprt)
{
    static void (*ptr) (SVCXPRT *xprt) = NULL;
    LIBRPC_SHIM_FUNC_VOID_RET("svcerr_noproc", xprt)
}

void svcerr_systemerr (SVCXPRT *xprt)
{
    static void (*ptr) (SVCXPRT *xprt) = NULL;
    LIBRPC_SHIM_FUNC_VOID_RET("svcerr_systemerr", xprt)
}

SVCXPRT *svcrtr_create (void)
{
    static SVCXPRT* (*ptr) (void) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(SVCXPRT*, "svcrtr_create",)
}

bool_t xdr_array (XDR *xdrs, caddr_t *addrp, u_int *sizep, u_int maxsize, u_int elsize, xdrproc_t elproc)
{
    static bool_t (*ptr) (XDR *xdrs, caddr_t *addrp, u_int *sizep, u_int maxsize, u_int elsize, xdrproc_t elproc) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_array", xdrs, addrp, sizep, maxsize, elsize, elproc)
}

bool_t xdr_bool (XDR *xdr, bool_t *bp)
{
    static bool_t (*ptr) (XDR *xdr, bool_t *bp) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_bool", xdr, bp)
}

bool_t xdr_bytes (XDR *xdr, char **cpp, u_int *sizep, u_int maxsize)
{
    static bool_t (*ptr) (XDR *xdr, char **cpp, u_int *sizep, u_int maxsize) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_bytes", xdr, cpp, sizep, maxsize)
}

bool_t xdr_char (XDR *xdr, char *cp)
{
    static bool_t (*ptr) (XDR *xdr, char *cp) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_char", xdr, cp)
}

bool_t xdr_enum (XDR *xdr, enum_t *ep)
{
    static bool_t (*ptr) (XDR *xdr, enum_t *ep) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_enum", xdr, ep)
}

void xdr_free(xdrproc_t proc, char *objp)
{
    static void (*ptr) (xdrproc_t proc, char *objp) = NULL;
    LIBRPC_SHIM_FUNC_VOID_RET("xdr_free", proc, objp)
}

bool_t xdr_int(XDR *xdr, int *ip)
{
    static bool_t (*ptr) (XDR *xdr, int *ip) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_int", xdr, ip)
}

bool_t xdr_long (XDR *xdr, long *lp)
{
    static bool_t (*ptr) (XDR *xdr, long *lp) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_long", xdr, lp)
}

bool_t xdr_opaque (XDR *xdr, caddr_t cp, u_int cnt)
{
    static bool_t (*ptr) (XDR *xdr, caddr_t cp, u_int cnt) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_opaque", xdr, cp, cnt)
}

bool_t xdr_pointer (XDR *xdrs, char **objpp, u_int obj_size, xdrproc_t xdr_obj)
{
    static bool_t (*ptr) (XDR *xdrs, char **objpp, u_int obj_size, xdrproc_t xdr_obj);
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_pointer", xdrs, objpp, obj_size, xdr_obj)
}

bool_t xdr_quad_t (XDR *xdrs, quad_t *llp)
{
    static bool_t (*ptr) (XDR *xdrs, quad_t *llp) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_quad_t", xdrs, llp)
}

bool_t xdr_reference (XDR *xdrs, caddr_t *pp, u_int size, xdrproc_t proc)
{
    static bool_t (*ptr) ( XDR *xdrs, caddr_t *pp, u_int size, xdrproc_t proc) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_reference", xdrs, pp, size, proc)
}

bool_t xdr_short (XDR *xdr, short *sp)
{
    static bool_t (*ptr) (XDR *xdr, short *sp) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_short", xdr, sp)
}

bool_t xdr_string (XDR *xdr, char **cpp, u_int maxsize)
{
    static bool_t (*ptr) (XDR *xdr, char **cpp, u_int maxsize) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_string", xdr, cpp, maxsize)
}

bool_t xdr_u_char (XDR *xdr, u_char *cp)
{
    static bool_t (*ptr) (XDR *xdr, u_char *cp) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_u_char", xdr, cp)
}

bool_t xdr_u_hyper (XDR *xdrs, u_quad_t *ullp)
{
    static bool_t (*ptr) (XDR *xdrs, u_quad_t *ullp) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_u_hyper", xdrs, ullp)
}

bool_t xdr_u_int (XDR *xdr, u_int *uip)
{
    static bool_t (*ptr) (XDR *xdr, u_int *uip) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_u_int", xdr, uip)
}

bool_t xdr_u_quad_t (XDR *xdrs, u_quad_t *ullp)
{
    static bool_t (*ptr) (XDR *xdrs, u_quad_t *ullp) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_u_quad_t", xdrs, ullp)
}

bool_t xdr_u_short (XDR *xdr, u_short *usp)
{
    static bool_t (*ptr) (XDR *xdr, u_short *usp) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_u_short", xdr, usp)
}

bool_t xdr_vector (XDR *xdrs, char *basep, u_int nelem, u_int elemsize, xdrproc_t xdr_elem)
{
    static bool_t (*ptr) (XDR *xdrs, char *basep, u_int nelem, u_int elemsize, xdrproc_t xdr_elem) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_vector", xdrs, basep, nelem, elemsize, xdr_elem)
}

bool_t xdr_void (void)
{
    static bool_t (*ptr) (void) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_void",)
}

void xprt_register(SVCXPRT *xprt)
{
    static void (*ptr) (SVCXPRT *xprt) = NULL;
    LIBRPC_SHIM_FUNC_VOID_RET("xprt_register", xprt)
}

void xprt_unregister (SVCXPRT *xprt)
{
    static void (*ptr) (SVCXPRT *xprt) = NULL;
    LIBRPC_SHIM_FUNC_VOID_RET("xprt_unregister", xprt)
}

bool_t xdr_u_long (XDR *xdr, u_long *ulp)
{
    static bool_t (*ptr) (XDR *xdr, u_long *ulp) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_u_long", xdr, ulp)
}

void clnt_destroy(CLIENT *client)
{
    static void (*ptr) (CLIENT *client) = NULL;
    LIBRPC_SHIM_FUNC_VOID_RET ("clnt_destroy", client)
}

void xdr_destroy_common(xdr_s_type *xdr)
{
    static void (*ptr) (xdr_s_type *xdr) = NULL;
    LIBRPC_SHIM_FUNC_VOID_RET ("xdr_destroy_common", xdr)
}

bool_t xdr_reply_msg_start( xdr_s_type *xdr, opaque_auth *verf)
{
    static bool_t (*ptr)( xdr_s_type *xdr, opaque_auth *verf) = NULL;
    LIBRPC_SHIM_FUNC_NON_VOID_RET(bool_t, "xdr_reply_msg_start", xdr, verf)
}
