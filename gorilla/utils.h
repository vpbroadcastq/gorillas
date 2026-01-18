#pragma once
#include <utility>
#include <random>


class IRandom {
public:
    virtual ~IRandom() = default;
    // Generate a random int on [lo, hi]
    virtual int irand(int lo, int hi) = 0;
};


class Random : public IRandom {
    std::mt19937 rng_;
public:
    Random();
    virtual int irand(int lo, int hi) override;
};



class IOut {
public:
    virtual ~IOut() = default;
    virtual void operator++() = 0;
    virtual IOut& operator*() = 0;
    virtual void operator=(char c) = 0;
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

    virtual void operator++() override {
        ++out_;
    }

    virtual IOut& operator*() override {
        return *this;
    }

    virtual void operator=(char c) override {
        *out_ = c;
    }
};




