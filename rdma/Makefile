include ../Config

RDMA_OBJ = rdma.o utils.o dev.o link.o ipoib.o memory.o stats.o protocols.o providers.o monitor.o
TARGETS=rdma

all:	$(TARGETS) $(LIBS)

rdma:	$(RDMA_OBJ)
	$(QUIET_LINK)$(CC) $^ -o $@

install: all
	install -m 0755 $(TARGETS) $(DESTDIR)$(SBINDIR)

clean:
	rm -f $(RDMA_OBJ) $(TARGETS)
