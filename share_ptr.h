#include <atomic>
#include <cassert>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <set>
#include <stack>
#include <vector>
#ifndef __SHARE_PTR_H__
#define __SHARE_PTR_H__
#if __cplusplus < 11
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
            static thread_local stack<vector<pointer *> *> Regist;

        public:
            class chain
            {
            public:
                enum ASIGN : unsigned char
                {
                    Asign = 'A',
                    Content = 'B',
                    Current = 'C',
                    Free = 'F',
                    Reserve = 'R'
                };
                atomic<ASIGN> asign;
                bool scan;
                short next;
                atomic<short> count, serial;
                short scans, _r[3];
                mutex latch;
                pointer *refer = nullptr;
                ~chain()
                {
                    assert(asign == Asign || asign == Current || asign == Reserve);
                    refer = nullptr;
                }
                static chain *state(chain *ptr)
                {
                    chain *ch = ptr;
                    for (; ch->asign != Asign && ch->asign != Current && ch->asign != Reserve; ch = ch + ch->next)
                        ;
                    return ch;
                }
            };
            enum Ref
            {
                Count,
                Weak
            };
            mutable shared_mutex latch;
            chain *ptr = nullptr, *refer = nullptr;
            short id = 0, serial = 0;
            Ref rc = Count;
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
            page()
            {
                this->offset = 0;
                for (int i = 0; i < sizeof(ptr) / (sizeof(T)); i++)
                {

                    ptr[i].asign = pointer::chain::Free;
                    ptr[i].next = (i + 1) * sizeof(T) < sizeof(ptr) ? 1 : -i;
                }
            };
            ~page() {
            };
            T *alloc(size_t size = 1);
            void free(T *ch);
        };

        class allocate
        {
        private:
            set<page<> *> usage;

        public:
            using cache = page<page<>, CACHEPAGES, alignof(page<>)>;
            static short serial;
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
                func(real);
                if (!real->scan)
                {
                    real->scan = !real->scan;
                    int len = 0;
                    pointer::chain *c[1 << sizeof(int)] = {nullptr}, **r;
                    real->latch.lock();
                    if (real->asign == pointer::chain::Asign)
                    {
                        for (pointer *p = real->refer;;)
                        {
                            len++;
                            if (p->sible != real->refer)
                                p = p->sible;
                            else
                                break;
                        }
                        if (len <= sizeof(c) / sizeof(c[0]))
                            r = c;
                        else
                            r = new pointer::chain *[len]
                            { nullptr };
                        for (pointer *p = real->refer;;)
                        {
                            p->latch.lock_shared();
                            if (p->serial != serial)
                            {
                                r[p->id] = p->refer;
                            }
                            p->latch.unlock_shared();
                            if (p->sible != real->refer)
                                p = p->sible;
                            else
                                break;
                        }
                    }
                    real->latch.unlock();
                    for (int i = 0; i < len; i++)
                        if (r[i])
                            travel(r[i], func);
                    if (len > sizeof(c) / sizeof(c[0]))
                        delete[] r;
                }
            }
        };
        void (*const scan)() = allocate::scan;
    }

    template <typename _Tp,
              bool = is_array<_Tp>::value, bool = is_void<_Tp>::value>
    class share_ptr_access : protected shared_ptr<_Tp>
    {
    public:
        using shared_ptr<_Tp>::operator*;
        using shared_ptr<_Tp>::operator->;
    };
    template <typename _Tp>
    class share_ptr_access<_Tp, false, true> : protected shared_ptr<_Tp>
    {
    public:
        using shared_ptr<_Tp>::operator->;
    };
    template <typename _Tp>
    class share_ptr_access<_Tp, true, false> : protected shared_ptr<_Tp>
    {
    public:
        using shared_ptr<_Tp>::operator[];
    };
    template <typename T>
    class share_ptr : public gc::pointer, public share_ptr_access<T>
    {
        template <typename... _Args>
        using _Constructible = typename enable_if<
            is_constructible<T, _Args...>::value>::type;
        template <typename _Arg>
        using _Assignable = typename enable_if<
            is_assignable<shared_ptr<T> &, shared_ptr<_Arg> &>::value, share_ptr>::type;

    private:
        enum Set
        {
            Copy,
            Move
        };
        template <typename _T>
        using shared_ptr = share_ptr_access<_T>::shared_ptr;
        size_t len, pos;
        share_ptr(Ref);
        void reset() { set<T>(nullptr); }
        template <typename _T>
        void set(const share_ptr<_T> &, shared_mutex *latch = nullptr, Set oper = Copy);

    public:
        share_ptr() {};
        template <typename _Yp,
                  typename = _Constructible<const _Yp &>>
        share_ptr(const share_ptr<_Yp> &ptr) { this->operator= <_Yp>(ptr); }
        share_ptr(const share_ptr &);
        template <typename _Yp,
                  typename = _Constructible<const _Yp &>>
        share_ptr(share_ptr<_Yp> &&ptr) { this->operator= <_Yp>(std::move(ptr)); }
        share_ptr(share_ptr &&);
        share_ptr(nullptr_t);
        ~share_ptr();
        template <typename _Yp>
        _Assignable<_Yp> &operator=(const share_ptr<_Yp> &) noexcept;
        share_ptr &operator=(const share_ptr &ptr) noexcept { return operator= <T>(ptr); }
        template <typename _Yp>
        _Assignable<_Yp> &operator=(share_ptr<_Yp> &&) noexcept;
        share_ptr &operator=(share_ptr &&ptr) noexcept { return operator= <T>(std::move(ptr)); }
        void *operator new(std::size_t) = delete;
        void *operator new[](std::size_t) = delete;
        template <typename T0>
        static share_ptr<T> make_share(T0, size_t);
        template <typename _T>
        friend class share_ptr;
    };
    template <typename T>
    inline share_ptr<T>::share_ptr(Ref r)
    {
        rc = r;
    }
    template <typename T>
    inline share_ptr<T>::share_ptr(const share_ptr &ptr)
    {
        this->operator=(ptr);
    }
    template <typename T>
    inline share_ptr<T>::share_ptr(share_ptr &&ptr)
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
        if (refer)
            set<T>(nullptr);
        gc::allocate::latch.unlock_shared();
    }
    template <typename T>
    template <typename _Yp>
    inline share_ptr<T>::_Assignable<_Yp> &share_ptr<T>::operator=(const share_ptr<_Yp> &ptr) noexcept
    {
        if (rc == Weak)
            return *this;
        share_ptr<T> assign(Count);

        gc::allocate::latch.lock_shared();
        assign.set<_Yp>(ptr, &ptr.latch);
        set<T>(assign, &latch, Move);
        gc::allocate::latch.unlock_shared();
        return *this;
    };
    template <typename T>
    template <typename _Yp>
    inline share_ptr<T>::_Assignable<_Yp> &share_ptr<T>::operator=(share_ptr<_Yp> &&ptr) noexcept
    {
        if (rc == Weak)
            return *this;
        share_ptr<T> assign;
        gc::allocate::latch.lock_shared();
        assign.set(ptr, &ptr.latch, Move);
        set(assign, &latch, Move);
        gc::allocate::latch.unlock_shared();
        return *this;
    };
    template <typename T>
    template <typename _T>
    inline void share_ptr<T>::set(const share_ptr<_T> &ptr, shared_mutex *latch, Set oper)
    {
        shared_ptr<T> reserve;
        if (latch)
            if (oper == Copy && latch == &ptr.latch)
                latch->lock_shared();
            else
                latch->lock();
        if (((shared_ptr<T>)*this) != ptr)
        {
            if (refer)
            {
                if (this->rc == Count)
                {
                    if (gc::allocate::syn && this->serial != gc::allocate::serial)
                        this->refer->serial = gc::allocate::serial;
                    this->refer->count--;
                }
                if (gc::allocate::syn && this->serial != gc::allocate::serial)
                {
                    this->serial = gc::allocate::serial;
                }
                this->refer = nullptr;
            }
            if (this->get())
            {
                if (latch == &this->latch)
                {
                    reserve = (shared_ptr<T>)*this;
                }
                shared_ptr<T>::operator=(nullptr);
            }
            if (ptr.get())
                if (oper == Copy)
                    this->shared_ptr<T>::operator=(ptr);
                else
                    this->shared_ptr<T>::operator=(std::move(const_cast<share_ptr<_T> &>(ptr)));
            if (ptr.refer)
            {
                if (gc::allocate::syn && this->serial != gc::allocate::serial)
                {
                    this->serial = gc::allocate::serial;
                }
                this->refer = ptr.refer;
                if (oper == Copy)
                {
                    if (this->rc == Count)
                        this->refer->count++;
                }
                else
                {
                    if (gc::allocate::syn && ptr.serial != gc::allocate::serial)
                    {
                        ptr.refer->serial = gc::allocate::serial;
                        const_cast<share_ptr<_T> &>(ptr).serial = gc::allocate::serial;
                    }
                    const_cast<share_ptr<_T> &>(ptr).refer = nullptr;
                    if (this->rc != Weak && ptr.rc == Weak)
                        this->refer->count++;
                    if (this->rc == Weak && ptr.rc != Weak)
                    {
                        this->refer->count--;
                    }
                }
            }
        }
        this->len = ptr.len;
        this->pos = ptr.pos;
        if (latch)
            if (oper == Copy && latch == &ptr.latch)
                latch->unlock_shared();
            else
                latch->unlock();
    }
    inline const char *newshare_ptr = "Cant new a object of type having share_ptr as base or member";
    template <typename T>
    template <typename T0>
    inline share_ptr<T> share_ptr<T>::make_share(T0 func, size_t size)
    {
        share_ptr<T> ptr(share_ptr<T>::Weak);
        vector<gc::pointer *> regist, reach;
        gc::pointer::Regist.push(&regist);
        ((shared_ptr<T> &)ptr) = func();
        gc::pointer::Regist.pop();
        for (vector<gc::pointer *>::iterator it = regist.begin(); it != regist.end();)
            if ((char *)*it - (char *)ptr.get() > sizeof(typename remove_extent<T>::type) * size || (char *)*it < (char *)ptr.get())
            {
                reach.push_back(*it);
                *it = nullptr;
                it = regist.erase(it);
            }
            else
                it++;
        if (!reach.empty())
            throw newshare_ptr;
        if (!regist.empty())
        {
            ptr.refer = gc::allocate::alloc(sizeof(gc::pointer::chain));
            for (int i = 0; i < regist.size(); i++)
            {
                regist[i]->ptr = ptr.refer;
                if (i < regist.size() - 1)
                    regist[i]->sible = regist[i + 1];
                else
                    regist[i]->sible = regist[0];
                regist[i]->id = i;
            }
            ptr.refer->refer = regist[0];
        }
        ptr.len = size;
        return ptr;
    };
    template <class T, class... Tpes>
    inline share_ptr<_NonArray<T>> make_share(Tpes &&..._Args)
    {
        return forward<share_ptr<T>>(share_ptr<T>::make_share([&_Args...]()
                                                              { return make_shared<T>(_Args...); }, 1));
    };
#if __glibcxx_shared_ptr_arrays >= 201707L
    template <class T>
    inline share_ptr<_UnboundedArray<T>> make_share(size_t size)
    {
        return share_ptr<T>::make_share([&size]()
                                        { return make_shared<T>(size); }, size);
    }
    template <class T>
    inline share_ptr<_UnboundedArray<T>> make_share(size_t size, std::remove_extent_t<T> &u)
    {
        return share_ptr<T>::make_share([&size, &u]()
                                        { return make_shared<T>(size, u); }, size);
    }
#endif
}
namespace std
{
    using namespace reference;
}
#undef CACHEPAGES
#endif
