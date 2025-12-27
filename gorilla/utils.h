#pragma once
#include <utility>


class IOut;

class IPxy {
public:
    virtual ~IPxy() = default;
    virtual void operator=(char) = 0; // TODO - void?
};


class Pxy {
    IOut* p_ {};
public:
    explicit Pxy(IOut* p) : p_{p} {}
    void operator=(char c);
};


class IOut {
public:
    virtual ~IOut() = default;
    virtual void operator++() = 0;
    virtual Pxy operator*() = 0;
    virtual void putc(char) = 0;
};


template <typename Container>
IOut& operator<<(IOut& out, const Container& c) {
    for (const char ch : c) {
        *out = ch;
        ++out;
    }
    return out;
}


template<typename OIt>
class Out : public IOut {
    OIt out_ {};
public:
    explicit Out(OIt&& out) : out_{std::move(out)} {}
    
    virtual void putc(char c) override {
        *out_ = c;
        ++out_;
    }

    virtual void operator++() override {
        // Do nothing; rely on putc to increment the iterator
    }

    virtual Pxy operator*() override {
        return Pxy(this);
    }
};



