ifndef BUILDIR
BUILDIR=.
endif
default: $(BUILDIR)/doctest
	LD_LIBRARY_PATH=$(BUILDIR) ./$<
$(BUILDIR)/libshare_ptr.so: share_ptr.cpp
	g++ -g -fPIC -shared $< -o $@
$(BUILDIR)/doctest: doctest.cpp $(BUILDIR)/libshare_ptr.so
	g++ -g doctest.cpp -L $(BUILDIR) -lshare_ptr -o $@
