lib_LTLIBRARIES = librpc.la
librpc_la_SOURCES = svc.c svc_clnt_common.c xdr.c rpc.c ops.c clnt.c
librpc_la_CFLAGS = -Wall -Wundef -Wstrict-prototypes -Wno-trigraphs
librpc_la_CPPFLAGS = -D__packed__= \
			-DIMAGE_APPS_PROC \
			-DFEATURE_Q_SINGLE_LINK \
			-DFEATURE_Q_NO_SELF_QPTR \
			-DFEATURE_LINUX \
			-DFEATURE_NATIVELINUX \
			-DFEATURE_DSM_DUP_ITEMS \
			-Irpc \
			-I$(KERNEL_DIR)/arch/arm/include
librpc_la_LDFLAGS = -shared -version-info 1:0:0
librpc_la_LIBADD = $(requiredlibs)
