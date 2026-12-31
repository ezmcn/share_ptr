#include <cmath>
#include <cstdlib>
#include <iostream>
#include <map>
#include <string>
#include <thread>
#ifndef __SHARE_PTR_H__
#include "share_ptr.h"
#endif
extern char _etext;      // /usr/lib64/ldscripts/elf_x86_64.x
extern char __bss_start; // /usr/lib64/ldscripts/elf_x86_64.x
extern char _end;        // /usr/lib64/ldscripts/elf_x86_64.x
namespace reference
{
    constexpr static void *etext = &_etext;
    constexpr static void *end = &_end;
    static bool heap(void *ptr)
    {
        static thread_local void *stack_addr;
        static thread_local size_t stack_size;
        if (stack_addr == nullptr)
        {
            pthread_t thread = pthread_self();
            int s;
            pthread_attr_t attr;
            s = pthread_getattr_np(thread, &attr);
            s = pthread_attr_getstack(&attr, &stack_addr, &stack_size);
        }
        return (ptr > stack_addr + stack_size || ptr < stack_addr) && (ptr > end || ptr < etext);
    };
    namespace gc
    {
        thread_local stack<vector<pointer *> *> pointer::Regist;
        short allocate::serial;
        bool allocate::syn;
        shared_mutex allocate::latch, allocate::Latch;
        vector<allocate::cache *> caches;
        set<page<> *> pages;
        set<page<> *> reserve;
        mutex lock;
        thread_local allocate allocal;
        template <typename T, short S, size_t A>
        T *page<T, S, A>::alloc(size_t size)
        {
            T *result = nullptr;
            gc::allocate::latch.lock_shared();
            latch.lock();
            T *ch = &ptr[0] + offset;
            T *sible = ch;
            int i = 0;
            for (; i < size; i++, sible = sible + sible->next)
                if (sible->asign != pointer::chain::Free)
                    break;
            if (i == size)
            {
                new (ch) T;
                offset = sible - &ptr[0];
                int i = 0;
                T *sible = ch;
                for (; i < size; i++, sible = sible + sible->next)
                {
                    if (i)
                        sible->asign = pointer::chain::Content;
                    else
                        sible->asign = pointer::chain::Asign;
                    if (i == size - 1)
                        sible->next = ch - sible;
                }
                result = ch;
            }
            latch.unlock();
            gc::allocate::latch.unlock_shared();
            return result;
        }
        template <typename T, short S, size_t A>
        void page<T, S, A>::free(T *ch)
        {
            gc::allocate::latch.lock_shared();
            latch.lock();
            ch->~T();
            for (T *ptr = ch;;)
            {
                ptr->asign = pointer::chain::Free;
                T *sible = ptr + ptr->next;
                if (sible == ch)
                    ptr->next = &this->ptr[0] + this->offset - ptr;
                ptr = sible;
                if (ptr == ch)
                    break;
            }
            offset = ch - &ptr[0];
            latch.unlock();
            gc::allocate::latch.unlock_shared();
        }
        allocate::allocate(/* args */)
        {
        }

        allocate::~allocate()
        {
            lock.lock();
            for (page<> *p : allocal.usage)
            {
                pages.erase(p);
                reserve.insert(p);
            }
            lock.unlock();
        }
        pointer::chain *allocate::alloc(float size)
        {
            pointer::chain *c = nullptr;
            for (page<> *p : allocal.usage)
            {
                c = p->alloc(ceil(size / sizeof(*c)));
                if (c)
                    return c;
            }
            lock.lock();
            for (page<> *p : reserve)
            {
                pointer::chain *c = p->alloc();
                if (c)
                {
                    reserve.erase(p);
                    allocal.usage.insert(p);
                }
            }
            if (!c)
            {
                page<> *p = nullptr;
                for (allocate::cache *cache : caches)
                {
                    p = cache->alloc();
                    if (p)
                        break;
                }
                if (!p)
                {
                    Latch.lock();
                    allocate::cache *cache = new allocate::cache[1];
                    Latch.unlock();
                    new (cache) allocate::cache;
                    p = cache->alloc();
                    caches.push_back(cache);
                    allocal.usage.insert(p);
                    pages.insert(p);
                }
                c = p->alloc(ceil(size / sizeof(*c)));
            }
            lock.unlock();
            return c;
        }
        void allocate::free(pointer::chain *ch)
        {
            getpage(ch)->free(ch); // (page<> *)((size_t)ch & ~(alignof(page<>) - 1));
        }
        void allocate::scan()
        {
            cout << __func__ << " " << __FILE__ << __LINE__ << endl;
            vector<page<> *> vect;
            latch.lock();
            if (!syn)
                syn = !syn;
            serial++;
            if (!serial)
                serial++;
            latch.unlock();
            Latch.lock();
            for (allocate::cache *p : caches)
                for (int i = 0; i < sizeof(p->ptr) / sizeof(p->ptr[0]); i++)
                    if (p[0].ptr[i].asign == pointer::chain::Asign)
                        vect.push_back(&p[0].ptr[i]);
            Latch.unlock();
            set<pointer::chain *> reach, total;
            for (page<> *p : vect)
            {
                p->latch.lock();
                for (int i = 0; i < sizeof(p->ptr) / sizeof(pointer::chain); i++)
                {
                    if (p->ptr[i].asign == pointer::chain::Asign)
                    {
                        if (p->ptr[i].scan)
                            p->ptr[i].scan = !p->ptr[i].scan;
                        total.insert(&p->ptr[i]);
                    }
                    if (p->ptr[i].asign == pointer::chain::Reserve)
                        free(&p->ptr[i]);
                }
                p->latch.unlock();
            }
            for (pointer::chain *real : total)
                if (!real->scan)
                {
                    travel(real, [&reach, &total](pointer::chain *real)
                           { real->scans++; });
                    real->scans--;
                }
            for (pointer::chain *real : total)
            {
                if (real->count > real->scans || real->serial == serial)
                    reach.insert(real);
                if (real->scan)
                    real->scan = !real->scan;
            }
            while (!reach.empty())
            {
                for (pointer::chain *real : reach)
                {
                    travel(real, [&total](pointer::chain *real)
                           {if (!real->scan)total.erase(real); });
                    if (real->asign == pointer::chain::Reserve)
                        free(real);
                }
                reach.clear();
                for (pointer::chain *real : total)
                    if (real->serial == serial)
                        reach.insert(real);
            }
            for (pointer::chain *real : total)
            {
                if (real->asign == pointer::chain::Asign)
                {
                    real->asign = pointer::chain::Current;
                    for (pointer *p = real->refer;;)
                    {
                        *p = nullptr;
                        if (real->count && p->sible != real->refer)
                            p = p->sible;
                        else
                            break;
                    }
                    if (!real->count)
                    {
                        gc::allocal.free(real);
                        break;
                    }
                    real->asign = pointer::chain::Asign;
                }
                else
                    free(real);
            }
            latch.lock();
            if (syn)
                syn = !syn;
            latch.unlock();
        }

        pointer::pointer(/* args */)
        {
            if (heap(this))
            {
                if (!Regist.empty())
                {
                    vector<pointer *> *regist = Regist.top();
                    regist->push_back(this);
                }
                else
                {
                    rc = Weak;
                    throw newshare_ptr;
                }
            }
            gc::allocate::latch.lock_shared();
            if (gc::allocate::syn)
                serial = gc::allocate::serial;
            gc::allocate::latch.unlock_shared();
        }

        pointer::~pointer()
        {
            if (ptr && !id)
            {
                assert((ptr->refer == this, !ptr->count));
                if (ptr->asign == chain::Asign)
                    if (gc::allocate::syn)
                    {
                        ptr->latch.lock();
                        ptr->asign = chain::Reserve;
                        ptr->latch.unlock();
                    }
                    else
                        gc::allocate::free(ptr);
            }
        }
        pointer &pointer::operator=(const pointer &ptr)
        {
            reset();
            return *this;
        }
    }
}
