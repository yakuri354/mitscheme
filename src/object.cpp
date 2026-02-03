#include <compare>
#include <memory>
#include <string>
#include "error.h"
#include "scheme.h"
#include "object.h"

std::string ToString(PObj o) {
    if (!o) {
        return "()";
    } else {
        return o->ToString();
    }
}

void Mark(PObj o, const std::function<bool(PObj)>& fn) {
    if (o) {
        if (fn(o)) {
            o->MarkLinks(fn);
        }
    }
}

void Object::MarkLinks(const std::function<bool(PObj)>&) {
}

void Object::Reset() {
}

PObj Number::Eval(std::shared_ptr<Environment>) {
    return shared_from_this();
}

std::string Number::ToString() {
    return std::to_string(value_);
}

Number::Number(int64_t value) : value_(value) {
}

int64_t Number::GetValue() const {
    return value_;
}

std::strong_ordering Number::operator<=>(const Number& other) const {
    return GetValue() <=> other.GetValue();
}

PObj Bool::Eval(std::shared_ptr<Environment>) {
    return shared_from_this();
}

std::string Bool::ToString() {
    return value_ ? "#t" : "#f";
}

Bool::Bool(bool value) : value_(value) {
}

bool Bool::GetValue() const {
    return value_;
}

PObj Symbol::Eval(std::shared_ptr<Environment> env) {
    return env->Resolve(name_);
}

std::string Symbol::ToString() {
    return GetName();
}

Symbol::Symbol(const std::string& name) : name_(name) {
}

const std::string& Symbol::GetName() const {
    return name_;
}

PObj Cell::Eval(std::shared_ptr<Environment> env) {
    auto fn = env->EvalOne(first_);
    if (!Is<Function>(fn)) {
        throw RuntimeError(std::string("Expected a callable in list evaluation, instead got ") +
                           ::ToString(fn));
    }
    return As<Function>(fn)->Call(env, second_);
}

void Cell::MarkLinks(const std::function<bool(PObj)>& fn) {
    Mark(GetFirst(), fn);
    Mark(GetSecond(), fn);
}

void Cell::Reset() {
    first_.reset();
    second_.reset();
}

std::string Cell::ToString() {
    auto lhs = ::ToString(GetFirst());
    auto rhs = ::ToString(GetSecond());

    if (!GetSecond()) {
        return "(" + lhs + ")";
    }

    if (Is<Cell>(GetSecond())) {
        return "(" + lhs + " " + rhs.substr(1);
    }

    return "(" + lhs + " . " + rhs + ")";
}

Cell::Cell(PObj first, PObj second)
    : first_(first), second_(second) {
}

PObj Cell::GetFirst() const {
    return first_;
}

void Cell::SetFirst(PObj obj) {
    first_ = obj;
}

PObj Cell::GetSecond() const {
    return second_;
}

void Cell::SetSecond(PObj obj) {
    second_ = obj;
}

Lambda::Lambda(std::shared_ptr<Environment> env, PObj args,
               PObj body)
    : env_(env), args_(args), body_(body) {
}

PObj Lambda::Eval(std::shared_ptr<Environment>) {
    throw RuntimeError("Cannot evaluate a lambda");
}

void Lambda::MarkLinks(const std::function<bool(PObj)>& fn) {
    Mark(env_, fn);
    Mark(args_, fn);
    Mark(body_, fn);
}

void Lambda::Reset() {
    env_.reset();
    args_.reset();
    body_.reset();
}

std::string Lambda::ToString() {
    return "<lambda>";
}

PObj Lambda::Call(std::shared_ptr<Environment> old_env,
                                     PObj arg) {
    auto curr_env = std::make_shared<Environment>(env_->GetInter(), env_);
    curr_env->Bind(args_, old_env->EvalList(arg));
    return As<Function>(curr_env->Resolve("__eval_many"))->Call(curr_env, body_);
}

PObj BuiltinFn::Eval(std::shared_ptr<Environment>) {
    throw RuntimeError("Cannot evaluate a builtin function");
}

std::string BuiltinFn::ToString() {
    return std::string("<builtin function ") + name_ + ">";
}

PObj BuiltinFn::Call(std::shared_ptr<Environment> env,
                                        PObj obj) {
    return fn_(env, obj);
}

BuiltinFn::BuiltinFn(const std::string& name, LispFn fn) : name_(name), fn_(fn) {
}

Environment::Environment(Interpreter* inter, std::shared_ptr<Environment> outer)
    : env_(), inter_(inter), outer_(outer) {
}

void Environment::Define(const std::string& name, PObj obj) {
    env_[name] = obj;
}

void Environment::Set(const std::string& name, PObj obj) {
    if (env_.find(name) != env_.end()) {
        env_[name] = obj;
        return;
    }

    if (outer_) {
        outer_->Set(name, obj);
    } else {
        throw NameError("Undefined variable: " + name);
    }
}

PObj Environment::Resolve(const std::string& name) {
    if (env_.find(name) != env_.end()) {
        return env_[name];
    }

    if (outer_) {
        return outer_->Resolve(name);
    }

    throw NameError("Undefined variable: " + name);
}

Interpreter* Environment::GetInter() {
    return inter_;
}

std::shared_ptr<Bool> Environment::BoolCoerce(PObj obj) {
    if (Is<Bool>(obj) && As<Bool>(obj)->GetValue() == false) {
        return Alloc<Bool>(false);
    } else {
        return Alloc<Bool>(true);
    }
}

PObj Environment::Eval(std::shared_ptr<Environment>) {
    throw RuntimeError("Cannot evaluate an environment");
}

PObj Environment::EvalOne(PObj obj) {
    if (!obj) {
        throw RuntimeError("Expected a callable, got ()");
    } else {
        return obj->Eval(As<Environment>(shared_from_this()));
    }
}

PObj Environment::EvalList(PObj obj) {
    if (!obj) {
        return nullptr;
    }

    auto c = AssertIs<Cell>(obj);
    return Alloc<Cell>(EvalOne(c->GetFirst()), EvalList(c->GetSecond()));
}

void Environment::Bind(PObj to, PObj from) {
    if (Is<Symbol>(to)) {
        Define(As<Symbol>(to)->GetName(), from);
    } else if (Is<Cell>(to)) {
        if (!Is<Cell>(from)) {
            throw RuntimeError("Failed to bind args");
        }
        Define(As<Symbol>(As<Cell>(to)->GetFirst())->GetName(), As<Cell>(from)->GetFirst());
        Bind(As<Cell>(to)->GetSecond(), As<Cell>(from)->GetSecond());
    } else if (!from && !to) {
        return;
    } else {
        throw RuntimeError("Wrong number of arguments passed to a function");
    }
}

void Environment::MarkLinks(const std::function<bool(PObj)>& fn) {
    Mark(outer_, fn);

    for (auto [k, v] : env_) {
        Mark(v, fn);
    }
}

void Environment::Reset() {
    env_.clear();
    outer_.reset();
}

std::string Environment::ToString() {
    return "<environment>";
}

PObj Dot::Eval(std::shared_ptr<Environment>) {
    throw RuntimeError("Cannot evaluate dot");
}

std::string Dot::ToString() {
    return "<dot>";
}