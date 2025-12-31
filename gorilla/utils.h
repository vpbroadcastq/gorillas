#pragma once
#include <utility>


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



