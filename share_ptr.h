#include <cassert>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <set>
#include <stack>
#include <vector>
#include <thread>
#ifndef __SHARE_PTR_H__
#define __SHARE_PTR_H__
#if _PSTL_VERSION_MAJOR < 11
#error GCC must support C++11 or later standards
#endif
#ifndef CACHEPAGES
#define CACHEPAGES 1 << __CHAR_BIT__
#endif
using namespace std;
namespace reference
{
    namespace gc
    {
        class pointer
        {
        protected:
            mutable shared_mutex latch;
            static thread_local stack<vector<pointer *> *> Stack;

        public:
            class chain
            {
            public:
                enum ASIGN : unsigned char
                {
                    Asign = 'A',
                    Content = 'B',
                    Current = 'C',
                    Free = 'F'
                };
                class content : public mutex
                {
                public:
                    pointer *refer;
                };
                ASIGN asign;
                bool scan;
                short next;
                atomic<short> count, ref;
                content *latch;
                chain *_r[sizeof(short)];
                void init()
                {
                    latch = new content;
                    latch->refer = nullptr;
                    for (int i = 0; i < sizeof(_r) / sizeof(_r[0]); i++)
                        _r[i] = nullptr;
                }
                void destroy()
                {
                    assert(asign == Asign || asign == Current);
                    latch->refer = nullptr;
                    delete latch;
                    latch = nullptr;
                    for (int i = 0; i < sizeof(_r) / sizeof(_r[0]); i++)
                        _r[i] = nullptr;
                }
                chain **getrefer(chain *page, size_t pos)
                {
                    chain *ch = this;
                    int len = (sizeof(*this) - sizeof(refer)) / sizeof(refer);
                    chain **ret;
                    for (int i = 0; i < pos / len; i++, ch = page + ch->next)
                        ;
                    if (pos % len > 1)
                    {
                        ch = page + ch->next;
                        ret = (chain **)&ch->latch;
                    }
                    else
                        ret = (chain **)ch->_r + pos % len;
                    return ret;
                }
                static chain *getchain(chain **ptr) { return (chain *)((size_t)ptr & ~(sizeof(chain) - 1)); }
                static chain *state(chain *page, chain **ptr)
                {
                    chain *ch = getchain(ptr);
                    for (; ch->asign != Asign && ch->asign != Current; ch = page + ch->next)
                        ;
                    return ch;
                }
            };
            chain *ptr = nullptr, **refer = &ptr;
            int id = 0;
            pointer *sible = nullptr;
            pointer(/* args */);
            pointer(nullptr_t) {};
            ~pointer();
            pointer &operator=(const pointer &);
            virtual void reset() {};
        };
        template <typename T = pointer::chain, short S = 1 << __CHAR_BIT__, size_t A = S * sizeof(T)>
        class alignas(A) page
        {
        public:
            T ptr[(S * sizeof(T) - sizeof(shared_mutex) * sizeof(short) - sizeof(long)) / sizeof(T)];
            mutex latch;
            mutable shared_mutex Latch;
            pointer::chain::ASIGN asign;
            short next, offset;
            page() {
            };
            ~page() {
            };
            void init()
            {
                this->offset = 0;
                for (int i = 0; i < sizeof(ptr) / (sizeof(T)); i++)
                {

                    ptr[i].asign = pointer::chain::Free;
                    ptr[i].next = (i + 1) * sizeof(T) < sizeof(ptr) ? (i + 1) : 0;
                }
            }
            void destroy() {}
            T *alloc(size_t size = 1);
            void free(T *ch);
            template <typename T1, typename T2>
            void syn(T *ch, T1 func, T2 sync);
        };

        class allocate
        {
        private:
            set<page<> *> usage;

        public:
            using cache = page<page<>, CACHEPAGES, alignof(page<>)>;
            static bool syn;
            static shared_mutex latch, Latch;
            allocate(/* args */);
            ~allocate();
            static pointer::chain *alloc(float size = sizeof(pointer::chain));
            static void free(pointer::chain *);
            static void scan();
            template <typename T>
            static T *address(T *ptr, int sign) { return ptr + (sign > 0 ? 1 : -1) * sizeof(allocate::cache) / sizeof(T); }
            static page<> *getpage(void *ptr) { return (page<> *)((size_t)ptr & ~(alignof(page<>) - 1)); }
            template <typename T>
            static void travel(pointer::chain *real, T func)
            {
                pointer::chain *ch = address<pointer::chain>(real, 1);
                if (ch->scan)
                    return;
                func(real);
                ch->scan = !ch->scan;
                for (pointer::chain *p = ch;;)
                {
                    for (int i = (p->asign == pointer::chain::Asign ? p->_r : (pointer::chain **)&p->latch) - (pointer::chain **)p; i < sizeof(*p) / sizeof(pointer::chain *); i++)
                        if (*((pointer::chain **)p + i))
                            travel(*((pointer::chain **)p + i), func);
                    p = (pointer::chain *)getpage(p) + p->next;
                    if (p == ch)
                        break;
                }
            }
        };
        template <typename T, short S, size_t A>
        template <typename T1, typename T2>
        inline void page<T, S, A>::syn(T *ch, T1 func, T2 sync)
        {
            if (allocate::syn)
                this->Latch.lock_shared();
            func();
            if (allocate::syn)
            {
                mutex *latch;
                if constexpr (is_pointer_v<decltype(ch->latch)>)
                    latch = ch->latch;
                else
                    latch = &ch->latch;
                if (ch->asign == pointer::chain::Asign)
                    latch->lock();
                sync();
                if (ch->asign == pointer::chain::Asign)
                    latch->unlock();

                this->Latch.unlock_shared();
            }
        }
        void (*const scan)() = allocate::scan;
    }
    template <typename T>
    class share_ptr : gc::pointer, shared_ptr<T>
    {
    private:
        enum Ref
        {
            Count,
            Stack,
            Weak
        };
        enum Set
        {
            Copy,
            Move
        };
        Ref rc = Stack;
        share_ptr(Ref);
        void reset() { set(nullptr); }
        void set(const share_ptr &, shared_mutex *latch = nullptr, Set oper = Copy);

    public:
        share_ptr() {};
        share_ptr(const share_ptr &);
        share_ptr(const share_ptr &&);
        share_ptr(nullptr_t);
        ~share_ptr();
        share_ptr &operator=(const share_ptr &) noexcept;
        share_ptr &operator=(const share_ptr &&) noexcept;
        using shared_ptr<T>::operator*;
        using shared_ptr<T>::operator->;
        void *operator new(std::size_t) = delete;
        void *operator new[](std::size_t) = delete;

    protected:
        template <class T0, class... Tpes>
        friend share_ptr<T0> make_share(Tpes &&..._Args);
    };
    template <typename T>
    inline share_ptr<T>::share_ptr(Ref r) : rc(r)
    {
    }
    template <typename T>
    inline share_ptr<T>::share_ptr(const share_ptr &ptr)
    {
        this->operator=(ptr);
    }
    template <typename T>
    inline share_ptr<T>::share_ptr(const share_ptr &&ptr)
    {
        this->operator=(std::move(ptr));
    }
    template <typename T>
    inline share_ptr<T>::share_ptr(nullptr_t)
    {
    }
    template <typename T>
    inline share_ptr<T>::~share_ptr()
    {
        gc::allocate::latch.lock_shared();
        if (*refer)
            set(nullptr);
        gc::allocate::latch.unlock_shared();
    }
    template <typename T>
    inline share_ptr<T> &share_ptr<T>::operator=(const share_ptr &ptr) noexcept
    {
        share_ptr<T> assign(Count);

        gc::allocate::latch.lock_shared();
        assign.set(ptr, &ptr.latch);
        set(assign, &latch, Move);
        gc::allocate::latch.unlock_shared();
        return *this;
    };
    template <typename T>
    inline share_ptr<T> &share_ptr<T>::operator=(const share_ptr &&ptr) noexcept
    {
        share_ptr<T> assign(Count);
        if (refer == &this->ptr && rc == Stack && ptr.refer == &ptr.ptr && ptr.rc == Stack)
            assign.rc = Stack;
        gc::allocate::latch.lock_shared();
        assign.set(ptr, &ptr.latch, Move);
        set(assign, &latch, Move);
        gc::allocate::latch.unlock_shared();
        return *this;
    };
    template <typename T>
    inline void share_ptr<T>::set(const share_ptr &ptr, shared_mutex *latch, Set oper)
    {
        shared_ptr<T> reserve;
        if (latch)
            latch->lock();
        if (((shared_ptr<T>)*this) != ptr)
        {
            if (*refer)
            {
                if (this->refer == &this->ptr && this->rc == Stack)
                    gc::allocate::getpage(*refer)->syn(*refer, [this]()
                                                       { (*this->refer)->count--; }, [this]()
                                                       { gc::pointer::chain *ch=gc::allocate::address<gc::pointer::chain>(*this->refer, 1);*(short*)&ch->count= (*this->refer)->count; });
                if (this->rc == Count || this->rc == Stack)
                    gc::allocate::getpage(*refer)->syn(*refer, [this]()
                                                       { (*this->refer)->ref--; }, [this]()
                                                       { gc::pointer::chain *ch=gc::allocate::address<gc::pointer::chain>(*this->refer, 1);*(short*)&ch->ref=(*this->refer)->ref; });
                if (refer == &this->ptr)
                    *refer = nullptr;
                else
                    gc::allocate::getpage(refer)->syn(gc::pointer::chain::getchain(refer), [this]()
                                                      { *this->refer = nullptr; }, [this]()
                                                      { *gc::allocate::address<gc::pointer::chain *>(this->refer, 1) = *this->refer; });
            }
            if (this->operator->())
            {
                if (latch == &this->latch)
                {
                    reserve = (shared_ptr<T>)*this;
                }
                shared_ptr<T>::operator=(nullptr);
            }
            if (ptr.operator->())
                if (oper == Copy)
                    this->shared_ptr<T>::operator=(ptr);
                else
                    this->swap(const_cast<share_ptr &>(ptr));
            if (*ptr.refer)
            {
                if (oper == Copy)
                {
                    if (refer == &this->ptr)
                        *refer = *ptr.refer;
                    else
                        gc::allocate::getpage(refer)->syn(gc::pointer::chain::getchain(refer), [this, &ptr]()
                                                          { *this->refer = *ptr.refer; }, [this]()
                                                          { *gc::allocate::address<gc::pointer::chain *>(this->refer, 1) = *this->refer; });
                    if (this->refer == &this->ptr && this->rc == Stack)
                        gc::allocate::getpage(*refer)->syn(*refer, [this]()
                                                           { (*this->refer)->count++; }, [this]()
                                                           { gc::pointer::chain *ch=gc::allocate::address<gc::pointer::chain>(*this->refer, 1);*(short*)&ch->count= (*this->refer)->count; });
                    if (this->rc == Count || this->rc == Stack)
                        gc::allocate::getpage(*refer)->syn(*refer, [this]()
                                                           { (*this->refer)->ref++; }, [this]()
                                                           { gc::pointer::chain *ch=gc::allocate::address<gc::pointer::chain>(*this->refer, 1);*(short*)&ch->ref=(*this->refer)->ref; });
                }
                else
                {
                    *refer = *ptr.refer;
                    *ptr.refer = nullptr;
                    if (this->refer == &this->ptr && this->rc == Stack && (ptr.refer != &ptr.ptr || ptr.rc != Stack))
                        gc::allocate::getpage(*refer)->syn(*refer, [this]()
                                                           { (*this->refer)->count++; }, [this]()
                                                           {gc::pointer::chain *ch=gc::allocate::address<gc::pointer::chain>(*this->refer, 1);*(short*)&ch->count= (*this->refer)->count; });
                    if ((this->refer != &this->ptr || this->rc != Stack) && ptr.refer == &ptr.ptr && ptr.rc == Stack)
                        gc::allocate::getpage(*refer)->syn(*refer, [this]()
                                                           { (*this->refer)->count--; }, [this]()
                                                           {gc::pointer::chain *ch=gc::allocate::address<gc::pointer::chain>(*this->refer, 1);*(short*)&ch->count= (*this->refer)->count; });
                }
            }
        }
        if (latch)
            latch->unlock();
    }
    template <class T0, class... Tpes>
    inline share_ptr<T0> make_share(Tpes &&..._Args)
    {
        share_ptr<T0> ptr(share_ptr<T0>::Weak);
        vector<gc::pointer *> regist;
        gc::pointer::Stack.push(&regist);
        ((shared_ptr<T0> &)ptr) = make_shared<T0>(_Args...);
        gc::pointer::Stack.pop();
        for (vector<gc::pointer *>::iterator it = regist.begin(); it != regist.end();)
            if ((char *)*it - (char *)&*ptr > sizeof(T0) || (char *)*it < (char *)&*ptr)
                it = regist.erase(it);
            else
                it++;
        if (!regist.empty())
        {
            *ptr.refer = gc::allocate::alloc(sizeof(gc::pointer::chain) + sizeof(gc::pointer::chain *) * (regist.size() - sizeof((*ptr.refer)->_r) / sizeof((*ptr.refer)->_r[0])));
            for (int i = 0; i < regist.size(); i++)
            {
                regist[i]->refer = (*ptr.refer)->getrefer((gc::pointer::chain *)gc::allocate::getpage(*ptr.refer), i);
                if (i < regist.size() - 1)
                    regist[i]->sible = regist[i + 1];
                else
                    regist[i]->sible = regist[0];
                regist[i]->id = i;
            }
            (*ptr.refer)->latch->refer = regist[0];
            // (*ptr.refer)->count++;
            // (*ptr.refer)->ref++;
        }
        return (share_ptr<T0> &)ptr;
    };
}
namespace std
{
    using namespace reference;
}
#undef CACHEPAGES
#endif
