#pragma once
#include <algorithm>
#include <cstddef>
template<class T, size_t N> struct Fixed {
 T a[N]{}; size_t n=0;
 void assign(size_t s,const T& v){n=std::min(s,N);std::fill(a,a+n,v);}
 void resize(size_t s){s=std::min(s,N);if(s>n)std::fill(a+n,a+s,T{});n=s;}
 size_t size() const{return n;} bool empty()const{return n==0;}
 void clear(){n=0;} void push_back(const T& v){if(n<N)a[n++]=v;}
 T* begin(){return a;} T* end(){return a+n;}const T* begin()const{return a;} const T* end()const{return a+n;}
 T* data(){return a;} const T* data()const{return a;}
 T& operator[](size_t i){return a[i];}const T& operator[](size_t i)const{return a[i];}
 void erase(T* first,T* last){auto count=last-first;std::move(last,a+n,first);n-=count;}
};
