#pragma once

#include <compare>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>
#include "error.h"
#include "scheme.h"

using PObj = std::shared_ptr<Object>;

std::string ToString(PObj o);
void Mark(PObj o, const std::function<bool(PObj)>& fn);

template <class T>
std::shared_ptr<T> As(const PObj& obj) {
    return std::dynamic_pointer_cast<T>(obj);
}

template <class T>
bool Is(const PObj& obj) {
    return std::dynamic_pointer_cast<T>(obj).get() != nullptr;
}

class Object : public std::enable_shared_from_this<Object> {
public:
    virtual PObj Eval(std::shared_ptr<Environment> env) = 0;
    virtual std::string ToString() = 0;
    virtual void MarkLinks(const std::function<bool(PObj)>&);
    virtual void Reset();
    virtual ~Object() = default;
};

class Number : public Object {
    int64_t value_;

public:
    virtual PObj Eval(std::shared_ptr<Environment> env);
    virtual std::string ToString();

    Number(int64_t value);
    int64_t GetValue() const;

    std::strong_ordering operator<=>(const Number& other) const;
};

class Bool : public Object {
    bool value_;

public:
    virtual PObj Eval(std::shared_ptr<Environment> env);
    virtual std::string ToString();

    Bool(bool value);
    bool GetValue() const;
};

class Symbol : public Object {
    std::string name_;

public:
    virtual PObj Eval(std::shared_ptr<Environment> env);
    virtual std::string ToString();

    Symbol(const std::string& name);
    const std::string& GetName() const;
};

class Cell : public Object {
    PObj first_, second_;

public:
    virtual PObj Eval(std::shared_ptr<Environment> env);
    virtual std::string ToString();
    virtual void Reset();
    virtual void MarkLinks(const std::function<bool(PObj)>&);

    Cell(PObj first, PObj second);

    PObj GetFirst() const;
    PObj GetSecond() const;

    void SetFirst(PObj obj);
    void SetSecond(PObj obj);
};

class Function : public Object {
public:
    virtual PObj Eval(std::shared_ptr<Environment> env) = 0;
    virtual std::string ToString() = 0;

    virtual PObj Call(std::shared_ptr<Environment> env,
                                         PObj arg) = 0;
};

class Lambda : public Function {
    std::shared_ptr<Environment> env_;
    PObj args_, body_;

public:
    Lambda(std::shared_ptr<Environment> env, PObj args,
           PObj body);
    virtual PObj Eval(std::shared_ptr<Environment> env);
    virtual std::string ToString();
    virtual void Reset();
    virtual void MarkLinks(const std::function<bool(PObj)>&);

    virtual PObj Call(std::shared_ptr<Environment> env,
                                         PObj arg);
};

class BuiltinFn : public Function {
    std::string name_;
    LispFn fn_;

public:
    virtual PObj Eval(std::shared_ptr<Environment> env);
    virtual std::string ToString();

    virtual PObj Call(std::shared_ptr<Environment> env,
                                         PObj arg);

    BuiltinFn(const std::string& name, LispFn fn);
};

class Environment : public Object {
    std::unordered_map<std::string, PObj> env_;
    Interpreter* inter_;
    std::shared_ptr<Environment> outer_;

public:
    Environment(Interpreter* inter, std::shared_ptr<Environment> outer);

    template <typename T, typename... Args>
    std::shared_ptr<T> Alloc(Args... args) {
        return inter_->AllocObject<T>(args...);
    }

    void Set(const std::string& name, PObj obj);
    void Define(const std::string& name, PObj obj);
    PObj Resolve(const std::string& name);
    Interpreter* GetInter();

    template <typename T>
    std::shared_ptr<T> AssertIs(PObj obj) {
        if (!std::is_same_v<T, Object> && !Is<T>(obj)) {
            throw RuntimeError(std::string("Encountered unexpected ") + ::ToString(obj));
        }
        return As<T>(obj);
    }

    template <typename T>
    std::vector<std::shared_ptr<T>> CollectListOf(PObj obj) {
        if (!obj) {
            return {};
        }

        auto list = AssertIs<Cell>(obj);
        std::vector<std::shared_ptr<T>> res;

        while (1) {
            res.push_back(AssertIs<T>(list->GetFirst()));
            if (list->GetSecond()) {
                list = AssertIs<Cell>(list->GetSecond());
            } else {
                break;
            }
        }

        return res;
    }

    PObj EvalList(PObj obj);
    PObj EvalOne(PObj obj);

    template <typename T>
    std::vector<std::shared_ptr<T>> CollectEvalList(PObj obj) {
        return CollectListOf<T>(EvalList(obj));
    }

    std::shared_ptr<Bool> BoolCoerce(PObj obj);

    void Bind(PObj to, PObj from);

    virtual PObj Eval(std::shared_ptr<Environment> env);
    virtual std::string ToString();
    virtual void MarkLinks(const std::function<bool(PObj)>&);
    virtual void Reset();
};

class Dot : public Object {
    virtual PObj Eval(std::shared_ptr<Environment> env);
    virtual std::string ToString();
};
