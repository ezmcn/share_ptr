ifndef BUILDIR
BUILDIR=.
endif
default: $(BUILDIR)/doctest
	LD_LIBRARY_PATH=$(BUILDIR) ./$<
$(BUILDIR)/libshare_ptr.so: share_ptr.cpp
	g++ -g --sysroot /usr/local -fPIC -shared $< -o $@
$(BUILDIR)/doctest: doctest.cpp $(BUILDIR)/libshare_ptr.so
	g++ -g --sysroot /usr/local doctest.cpp -L $(BUILDIR) -lshare_ptr -o $@
