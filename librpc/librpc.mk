
# sources and intermediate files are separated
vpath %.c $(SRCDIR)

CPPFLAGS += $(QCT_CPPFLAGS)
CPPFLAGS += -I$(SRCDIR)
#CPPFLAGS += -I$(SRCDIR)/rpc

#CFLAGS += $(QCT_CFLAGS)
# XXX muzzle warnings
CFLAGS   += $(patsubst -Werror,,$(QCT_CFLAGS))

all: liblibrpc.so.$(LIBVER)

liblibrpc.so.$(LIBVER): svc.c svc_clnt_common.c xdr.c rpc.c ops.c clnt.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(QCT_CFLAGS_SO) $(QCT_LDFLAGS_SO) -Wl,-soname,liblibrpc.so.$(LIBMAJOR) -o $@ $^



