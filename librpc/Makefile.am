AM_CFLAGS = \
        -fno-short-enums \
        -Wstrict-prototypes \
        -Wno-trigraphs \
        -g -O0 \
        -fno-inline \
        -fno-short-enums \
        -fpic \
        -DLINUX_HOST \
        -DRPC_LOG_TO_STDOUT_ONLY \
        -DRPC_OFFSET=0


AM_CPPFLAGS = \
        -I./

h_sources = \
        rpc/clnt.h \
        rpc/pmap_clnt.h \
        rpc/rpc.h \
        rpc/rpc_router_ioctl.h \
        rpc/svc.h \
        rpc/types.h \
        rpc/xdr.h \
        debug.h \
        librpc.h


requiredlibs = -lpthread

requiredlibs_shim = -ldl

library_includedir = $(pkgincludedir)/librpc
library_include_HEADERS = debug.h librpc.h

c_sources = xdr.c \
        clnt.c \
        ops.c \
        rpc.c \
        svc.c \
        svc_clnt_common.c

c_shim_sources = librpc_shim.c

lib_LTLIBRARIES = librpc.la
librpc_la_SOURCES = $(c_sources) $(h_sources)
librpc_la_CFLAGS = $(AM_CFLAGS)
librpc_la_CPPFLAGS = $(AM_CPPFLAGS)
librpc_la_LDFLAGS = -shared -version-info 1:0:0
librpc_la_LIBADD = $(requiredlibs)

lib_LTLIBRARIES += librpc_shim.a
librpc_shim_a_SOURCES = $(c_shim_sources) $(h_sources)
librpc_shim_a_CFLAGS = $(AM_CFLAGS)
librpc_shim_a_CPPFLAGS = $(AM_CPPFLAGS)
librpc_shim_a_LDFLAGS = -static -version-info 1:0:0
librpc_shim_a_LIBADD = $(requiredlibs_shim)
