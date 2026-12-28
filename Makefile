ifndef BUILDIR
BUILDIR=.
endif
ifdef SYSROOT
SYSR:=--sysroot $(SYSROOT)
endif
default: $(BUILDIR)/doctest
	LD_LIBRARY_PATH=$(BUILDIR) ./$<
$(BUILDIR)/libshare_ptr.so: share_ptr.cpp
	g++ -g $(SYSR) -fPIC -shared $< -o $@
$(BUILDIR)/doctest: doctest.cpp $(BUILDIR)/libshare_ptr.so
	g++ -g $(SYSR) doctest.cpp -L $(BUILDIR) -lshare_ptr -o $@
