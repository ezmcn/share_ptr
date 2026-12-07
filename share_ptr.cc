#include <condition_variable>
#include <stddef.h>
#include <cmath>
#include <iostream>
#include <cstdlib>
#include <semaphore.h>
#include <map>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/syscall.h>
#include <setjmp.h>
#include <thread_db.h>
#include <proc_service.h>
#include <sched.h>
#include <errno.h>
#include <signal.h>
#include <syslog.h>
#include <time.h>
#include <sys/resource.h>
#include <stdarg.h>
#include <fcntl.h>
#include <typeinfo>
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
        thread_local stack<vector<pointer *> *> pointer::Stack;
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
            for (; i < size; i++, sible = &ptr[0] + sible->next)
                if (sible->asign != pointer::chain::Free)
                    break;
            if (i == size)
            {
                ch->init();
                offset = sible - &ptr[0];
                this->syn(ch, [this, &ch, &size]()
                          {
                int i = 0;
                T *sible = ch;
                for (; i < size; i++, sible = &this->ptr[0] + sible->next)
                {
                    if (i)
                        sible->asign = pointer::chain::Content;
                    else
                        sible->asign = pointer::chain::Asign;
                    if (i == size - 1)
                        sible->next = ch - &ptr[0];
                } }, [this, &ch, &size]()
                          {
                    T *sible = ch;
                    for (int i = 0; i < size; i++, sible = &this->ptr[0] + sible->next)
                    {
                        T *pch = allocate::address<T>(sible, 1);
                        if constexpr (is_pointer_v<decltype(pch->latch)>)
                            if (sible->asign == pointer::chain::Asign)
                                pch->latch = sible->latch;
                        pch->asign = sible->asign;
                        pch->next = sible->next;
                    } });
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
            ch->destroy();
            this->syn(ch, [this, &ch]()
                      {
                for (T *ptr = ch;;)
                {
                    ptr->asign = pointer::chain::Free;
                    T *sible = &this->ptr[0] + ptr->next;
                    if (sible == ch)
                        ptr->next = this->offset;
                    ptr = sible;
                    if (ptr == ch)
                        break;
                } }, [this, &ch]()
                      {
                for (T *ptr = ch;;)
                {
                    T *pch = allocate::address<T>(ptr, 1);
                    pch->asign = pointer::chain::Free;
                    pch->next = ptr->next;
                    pch->latch = nullptr;
                    for (int i = 0; i < sizeof(ptr->_r) / sizeof(ptr->_r[0]); i++)
                        ptr->_r[i] = nullptr;
                    ptr = &this->ptr[0] + ptr->next;
                    if (ptr == ch)
                        break;
                } });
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
                c = p->alloc();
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
                    allocate::cache *cache = new allocate::cache[2];
                    Latch.unlock();
                    cache->init();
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
            latch.unlock();
            Latch.lock();
            for (allocate::cache *p : caches)
            {
                for (int i = 0; i < sizeof(p[0].ptr) / sizeof(p[0].ptr[0]); i++)
                {
                    p[0].ptr[i].Latch.lock();
                    memcpy(&p[1].ptr[i], &p[0].ptr[i], sizeof(p[0].ptr[i]));
                    p[0].ptr[i].Latch.unlock();
                }
            };
            Latch.unlock();
            latch.lock();
            if (syn)
                syn = !syn;
            latch.unlock();
            for (allocate::cache *p : caches)
                for (int i = 0; i < sizeof(p->ptr) / sizeof(p->ptr[0]); i++)
                    if (p[1].ptr[i].asign == pointer::chain::Asign)
                        vect.push_back(&p[1].ptr[i]);
            set<pointer::chain *> total, weak;
            for (page<> *p : vect)
            {
                for (int i = 0; i < sizeof(p->ptr) / sizeof(pointer::chain); i++)
                {
                    if (p->ptr[i].asign == pointer::chain::Asign && p->ptr[i].next)
                    {
                        if (p->ptr[i].ref)
                            total.insert(address<pointer::chain>(&p->ptr[i], -1));
                        if (p->ptr[i].count)
                            weak.insert(address<pointer::chain>(&p->ptr[i], -1));
                    }
                }
            }
            for (pointer::chain *real : weak)
                travel(real, [&total](pointer::chain *real)
                       { total.erase(real); });
            for (pointer::chain *real : total)
            {
                assert(real->asign == pointer::chain::Asign);
                real->asign = pointer::chain::Current;
                for (pointer *p = real->latch->refer;;)
                {
                    *p = nullptr;
                    if (real->ref && p->sible != real->latch->refer)
                        p = p->sible;
                    else
                        break;
                }
                if (!real->ref)
                {
                    gc::allocal.free(real);
                    break;
                }
                real->asign = pointer::chain::Asign;
            }
        }

        pointer::pointer(/* args */)
        {
            if (heap(this))
            {
                vector<pointer *> *regist = Stack.top();
                regist->push_back(this);
            }
        }

        pointer::~pointer()
        {
            if (refer != &ptr && !id)
            {
                chain *p = chain::state((chain *)allocate::getpage(refer), refer);
                assert((p->latch->refer == this, !p->ref));
                if (p->asign == chain::Asign)
                    gc::allocate::free(p);
            }
        }
        pointer &pointer::operator=(const pointer &ptr)
        {
            reset();
            return *this;
        }
    }
}

