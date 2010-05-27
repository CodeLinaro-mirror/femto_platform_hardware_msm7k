################################################################################
# -----------------------------------------------------------------------------
# Copyright (c) 2008 QUALCOMM Incorporated.  All Rights Reserved.
# QUALCOMM Proprietary and Confidential.
# -----------------------------------------------------------------------------
################################################################################

# sources and intermediate files are separated
vpath %.c $(SRCDIR)

CPPFLAGS += $(QCT_CPPFLAGS)
CPPFLAGS += -I$(SRCDIR)
CPPFLAGS += -I$(SRCDIR)/rpc
CPPFLAGS += -I$(KERNEL_DIR)/arch/arm/include

CFLAGS   += $(patsubst -Werror,,$(QCT_CFLAGS))

all: librpc.so.$(LIBVER)

librpc.so.$(LIBVER): svc.c svc_clnt_common.c xdr.c rpc.c ops.c clnt.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(QCT_CFLAGS_SO) $(QCT_LDFLAGS_SO) -Wl,-soname,librpc.so.$(LIBMAJOR) -o $@ $^


