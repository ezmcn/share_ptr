// Copyright (c) 2016-2026 doctest.h Authors
//
// Distributed under the MIT Software License
// See accompanying file LICENSE.txt or copy at
// https://opensource.org/licenses/MIT
//
// The documentation can be found at the library's page:
// https://github.com/doctest/doctest/blob/master/doc/markdown/readme.md

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "share_ptr.h"
using namespace reference;
class A
{
private:
    /* data */
public:
    share_ptr<A> p;
    A() { cout << __func__ << this << " " << __FILE__ << __LINE__ << endl; }
    ~A() { cout << __func__ << this << " " << __FILE__ << __LINE__ << endl; }
};
TEST_CASE("testing the factorial function") {
    share_ptr<A> ptr = std::move(make_share<A>());
    share_ptr<A> p = make_share<A>();
    p->p = make_share<A>();
    p->p->p = p;
    p = nullptr;
    gc::scan();
}