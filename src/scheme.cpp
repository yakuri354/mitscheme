#include "scheme.h"
#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <set>
#include "error.h"
#include "object.h"
#include "parser.h"
#include "tokenizer.h"

void Interpreter::AddBuiltin(const std::string &name, LispFn fn) {
    global_->Define(name, std::static_pointer_cast<Object>(global_->Alloc<BuiltinFn>(name, fn)));
}

void Interpreter::AddLispBuiltin(const std::string &name, const std::string &body) {
    global_->Define(name, RunEval(body));
}

void Interpreter::AddNumericListBuiltin(const std::string &name,
                                        std::function<bool(int64_t, int64_t)> fn) {
    AddBuiltin(name, [=](std::shared_ptr<Environment> env, PObj obj) {
        auto v = env->CollectListOf<Object>(obj);

        if (v.empty()) {
            return env->Alloc<Bool>(true);
        }

        auto last = env->EvalOne(v[0]);
        for (size_t i = 1; i < v.size(); i++) {
            auto next = env->EvalOne(v[i]);
            if (!Is<Number>(last) || !Is<Number>(next)) {
                throw RuntimeError("Expected a number in " + name);
            }
            if (!fn(As<Number>(last)->GetValue(), As<Number>(next)->GetValue())) {
                return env->Alloc<Bool>(false);
            }
        }

        return env->Alloc<Bool>(true);
    });
}

void Interpreter::DefineBasicBuiltins() {
    AddBuiltin("quote", [](std::shared_ptr<Environment> env, PObj obj) {
        auto c = env->AssertIs<Cell>(obj);
        if (c->GetSecond()) {
            throw RuntimeError("Too many arguments to 'quote'");
        } else {
            return c->GetFirst();
        }
    });

    AddBuiltin("__eval_many", [](std::shared_ptr<Environment> env, PObj obj) {
        auto curr = env->AssertIs<Cell>(obj);
        PObj last;
        do {
            last = env->EvalOne(curr->GetFirst());
            curr = As<Cell>(curr->GetSecond());
        } while (curr);
        return last;
    });

    AddBuiltin("lambda", [](std::shared_ptr<Environment> env, PObj obj) {
        std::shared_ptr<Cell> args;
        try {
            args = env->AssertIs<Cell>(obj);
            env->AssertIs<Cell>(args->GetSecond());
            env->CollectListOf<Symbol>(args->GetFirst());
        } catch (...) {
            throw SyntaxError("Ill-formed lambda");
        }
        return env->Alloc<Lambda>(env, args->GetFirst(), args->GetSecond());
    });

    AddBuiltin("define", [](std::shared_ptr<Environment> env, PObj obj) {
        std::shared_ptr<Cell> args;
        try {
            args = env->AssertIs<Cell>(obj);
        } catch (...) {
            throw SyntaxError("Ill-formed define");
        }
        if (Is<Cell>(args->GetFirst())) {
            std::vector<std::shared_ptr<Symbol>> syms;
            try {
                syms = env->CollectListOf<Symbol>(args->GetFirst());
            } catch (...) {
                throw SyntaxError("Ill-formed define");
            }
            auto lambda =
                env->Alloc<Lambda>(env, As<Cell>(args->GetFirst())->GetSecond(), args->GetSecond());
            env->Define(syms[0]->GetName(), lambda);
        } else if (Is<Symbol>(args->GetFirst())) {
            auto val = env->CollectEvalList<Object>(args->GetSecond());
            if (val.size() != 1) {
                throw SyntaxError("Ill-formed define of a variable");
            }
            env->Define(As<Symbol>(args->GetFirst())->GetName(), val[0]);
        } else {
            throw SyntaxError("Ill-formed define");
        }
        return nullptr;
    });

    AddBuiltin("set!", [](std::shared_ptr<Environment> env, PObj obj) {
        std::shared_ptr<Cell> args;
        try {
            args = env->AssertIs<Cell>(obj);
        } catch (...) {
            throw SyntaxError("Ill-formed define");
        }

        if (!Is<Symbol>(args->GetFirst())) {
            throw SyntaxError("Ill-formed set!");
        }
        auto val = env->CollectEvalList<Object>(args->GetSecond());
        if (val.size() != 1) {
            throw SyntaxError("Ill-formed set!");
        }

        auto varname = As<Symbol>(args->GetFirst())->GetName();

        env->Set(varname, val[0]);
        return nullptr;
    });

    AddBuiltin("if",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   std::vector<PObj> args;
                   try {
                       args = env->CollectListOf<Object>(obj);
                   } catch (...) {
                       throw SyntaxError("Ill-formed if");
                   }

                   if (args.size() < 2 || args.size() > 3) {
                       throw SyntaxError("Ill-formed if");
                   }

                   if (env->BoolCoerce(env->EvalOne(args[0]))->GetValue()) {
                       return env->EvalOne(args[1]);
                   } else if (args.size() == 3) {
                       return env->EvalOne(args[2]);
                   } else {
                       return nullptr;
                   }
               });

    AddBuiltin("symbol?", [](std::shared_ptr<Environment> env, PObj obj) {
        auto v = env->CollectEvalList<Object>(obj);
        if (v.size() != 1) {
            throw RuntimeError("The function 'symbol?' requires exactly one argument");
        }
        return env->Alloc<Bool>(Is<Symbol>(v[0]));
    });
}

void Interpreter::DefineBoolBuiltins() {
    global_->Define("#t", global_->Alloc<Bool>(true));
    global_->Define("#f", global_->Alloc<Bool>(false));

    AddBuiltin("boolean?", [](std::shared_ptr<Environment> env, PObj obj) {
        auto v = env->CollectEvalList<Object>(obj);
        if (v.size() != 1) {
            throw RuntimeError("The function 'boolean?' requires exactly one argument");
        }
        return env->Alloc<Bool>(Is<Bool>(v[0]));
    });

    AddBuiltin("not", [](std::shared_ptr<Environment> env, PObj obj) {
        auto v = env->CollectEvalList<Object>(obj);
        if (v.size() != 1) {
            throw RuntimeError("The function 'not' requires exactly one argument");
        }
        return env->Alloc<Bool>(!env->BoolCoerce(v[0])->GetValue());
    });

    AddBuiltin("and",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   auto v = env->CollectListOf<Object>(obj);
                   if (v.empty()) {
                       return env->Alloc<Bool>(true);
                   }
                   PObj last;
                   for (auto &x : v) {
                       last = env->EvalOne(x);
                       if (env->BoolCoerce(last)->GetValue() == false) {
                           break;
                       }
                   }
                   return last;
               });

    AddBuiltin("or",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   auto v = env->CollectListOf<Object>(obj);
                   if (v.empty()) {
                       return env->Alloc<Bool>(false);
                   }
                   PObj last;
                   for (auto &x : v) {
                       last = env->EvalOne(x);
                       if (env->BoolCoerce(last)->GetValue() == true) {
                           break;
                       }
                   }
                   return last;
               });
}

void Interpreter::DefineListBuiltins() {
    AddBuiltin("pair?", [](std::shared_ptr<Environment> env, PObj obj) {
        auto v = env->CollectEvalList<Object>(obj);
        if (v.size() != 1) {
            throw RuntimeError("The function 'pair?' requires exactly one argument");
        }
        return env->Alloc<Bool>(Is<Cell>(v[0]));
    });

    AddBuiltin("null?", [](std::shared_ptr<Environment> env, PObj obj) {
        auto v = env->CollectEvalList<Object>(obj);
        if (v.size() != 1) {
            throw RuntimeError("The function 'null?' requires exactly one argument");
        }
        return env->Alloc<Bool>(!v[0]);
    });

    AddBuiltin("list?",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   auto v = env->CollectEvalList<Object>(obj);
                   if (v.size() != 1) {
                       throw RuntimeError("The function 'list?' requires exactly one argument");
                   }
                   auto c = v[0];
                   while (1) {
                       if (!c) {
                           return env->Alloc<Bool>(true);
                       }
                       if (Is<Cell>(c)) {
                           c = As<Cell>(c)->GetSecond();
                       } else {
                           return env->Alloc<Bool>(false);
                       }
                   }
               });

    AddBuiltin("list", [](std::shared_ptr<Environment> env, PObj obj) {
        return env->EvalList(obj);
    });

    AddBuiltin("car",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   auto v = env->CollectEvalList<Cell>(obj);
                   if (v.size() != 1) {
                       throw RuntimeError("The function 'car' requires exactly one argument");
                   }
                   return v[0]->GetFirst();
               });

    AddBuiltin("set-car!",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   auto v = env->CollectListOf<Object>(obj);
                   if (v.size() != 2) {
                       throw SyntaxError("The form 'set-car!' requires exactly one argument");
                   }
                   As<Cell>(env->EvalOne(v[0]))->SetFirst(env->EvalOne(v[1]));
                   return nullptr;
               });

    AddBuiltin("cdr",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   auto v = env->CollectEvalList<Cell>(obj);
                   if (v.size() != 1) {
                       throw RuntimeError("The function 'cdr' requires exactly one argument");
                   }
                   return v[0]->GetSecond();
               });

    AddBuiltin("set-cdr!",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   auto v = env->CollectListOf<Object>(obj);
                   if (v.size() != 2) {
                       throw SyntaxError("The form 'set-cdr!' requires exactly one argument");
                   }
                   As<Cell>(env->EvalOne(v[0]))->SetSecond(env->EvalOne(v[1]));
                   return nullptr;
               });

    AddBuiltin("cons",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   auto v = env->CollectEvalList<Object>(obj);
                   if (v.size() != 2) {
                       throw RuntimeError("The form 'cons' requires exactly 2 arguments");
                   }
                   return env->Alloc<Cell>(v[0], v[1]);
               });

    AddBuiltin("list-tail",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   auto v = env->CollectEvalList<Object>(obj);
                   if (v.size() != 2) {
                       throw RuntimeError("The function 'list-ref' requires exactly two arguments");
                   }
                   auto ix = As<Number>(v[1])->GetValue();
                   auto l = As<Cell>(v[0]);
                   while (1) {
                       if (ix == 0) {
                           return l;
                       }
                       if (!l) {
                           throw RuntimeError("Bad list index");
                       }
                       l = As<Cell>(l->GetSecond());
                       ix--;
                   }
               });

    AddLispBuiltin("list-ref", R"(
        (lambda (l i) (car (list-tail l i)))
    )");
}

void Interpreter::DefineNumBuiltins() {
    AddBuiltin("+", [](std::shared_ptr<Environment> env, PObj obj) {
        auto v = env->CollectListOf<Object>(obj);
        int64_t res = 0;
        for (auto &x : v) {
            auto cur = env->EvalOne(x);
            if (!Is<Number>(cur)) {
                throw RuntimeError("Expected a number in +");
            }
            res += As<Number>(cur)->GetValue();
        }
        return env->Alloc<Number>(res);
    });

    AddBuiltin("-",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   auto v = env->CollectListOf<Object>(obj);
                   if (v.empty()) {
                       throw RuntimeError("Expected at least one argument in -");
                   }
                   auto val = env->EvalOne(v[0]);
                   if (!Is<Number>(val)) {
                       throw RuntimeError("Expected a number in -");
                   }
                   int64_t res = As<Number>(val)->GetValue();
                   if (v.size() == 1) {
                       return env->Alloc<Number>(-res);
                   }
                   for (size_t i = 1; i < v.size(); i++) {
                       auto cur = env->EvalOne(v[i]);
                       if (!Is<Number>(cur)) {
                           throw RuntimeError("Expected a number in -");
                       }
                       res -= As<Number>(cur)->GetValue();
                   }
                   return env->Alloc<Number>(res);
               });

    AddBuiltin("*", [](std::shared_ptr<Environment> env, PObj obj) {
        auto v = env->CollectListOf<Object>(obj);
        int64_t res = 1;
        for (auto &x : v) {
            auto cur = env->EvalOne(x);
            if (!Is<Number>(cur)) {
                throw RuntimeError("Expected a number in *");
            }
            res *= As<Number>(cur)->GetValue();
        }
        return env->Alloc<Number>(res);
    });

    AddBuiltin("/",
               [](std::shared_ptr<Environment> env,
                  PObj obj) -> PObj {
                   auto v = env->CollectListOf<Object>(obj);
                   if (v.empty()) {
                       throw RuntimeError("Expected at least one argument in /");
                   }
                   auto val = env->EvalOne(v[0]);
                   if (!Is<Number>(val)) {
                       throw RuntimeError("Expected a number in /");
                   }
                   int64_t res = As<Number>(val)->GetValue();
                   if (v.size() == 1) {
                       return env->Alloc<Number>(1 / res);
                   }
                   for (size_t i = 1; i < v.size(); i++) {
                       auto cur = env->EvalOne(v[i]);
                       if (!Is<Number>(cur)) {
                           throw RuntimeError("Expected a number in -");
                       }
                       res /= As<Number>(cur)->GetValue();
                   }
                   return env->Alloc<Number>(res);
               });

    AddBuiltin("number?", [](std::shared_ptr<Environment> env, PObj obj) {
        auto v = env->CollectEvalList<Object>(obj);
        if (v.size() != 1) {
            throw RuntimeError("The function 'number?' requires exactly one argument");
        }
        return env->Alloc<Bool>(Is<Number>(v[0]));
    });

    AddNumericListBuiltin("=", std::equal_to<>());
    AddNumericListBuiltin(">", std::greater<>());
    AddNumericListBuiltin("<", std::less<>());
    AddNumericListBuiltin(">=", std::greater_equal<>());
    AddNumericListBuiltin("<=", std::less_equal<>());

    AddBuiltin("max", [](std::shared_ptr<Environment> env, PObj obj) {
        std::vector<int64_t> v;
        for (auto x : env->CollectEvalList<Number>(obj)) {
            v.push_back(x->GetValue());
        }
        if (v.empty()) {
            throw RuntimeError("The function 'max' requires at least one argument");
        }
        return env->Alloc<Number>(*std::max_element(v.begin(), v.end()));
    });

    AddBuiltin("min", [](std::shared_ptr<Environment> env, PObj obj) {
        std::vector<int64_t> v;
        for (auto x : env->CollectEvalList<Number>(obj)) {
            v.push_back(x->GetValue());
        }
        if (v.empty()) {
            throw RuntimeError("The function 'max' requires at least one argument");
        }
        return env->Alloc<Number>(*std::min_element(v.begin(), v.end()));
    });

    AddBuiltin("abs", [](std::shared_ptr<Environment> env, PObj obj) {
        auto v = env->CollectEvalList<Number>(obj);
        if (v.size() != 1) {
            throw RuntimeError("Builtin abs requires exactly 1 argument");
        }
        return env->Alloc<Number>(std::abs(v[0]->GetValue()));
    });
}

Interpreter::Interpreter() : global_(new Environment(this, nullptr)) {
    DefineBasicBuiltins();
    DefineBoolBuiltins();
    DefineListBuiltins();
    DefineNumBuiltins();
}

PObj Interpreter::RunEval(const std::string &s) {
    std::istringstream is(s);

    Tokenizer tok{&is};

    auto root = Read(&tok);

    return global_->EvalOne(root);
}

std::string Interpreter::Run(const std::string &s) {
    std::string result;

    try {
        result = ::ToString(RunEval(s));
    } catch (...) {
        CollectGarbage();
        throw;
    }

    CollectGarbage();
    return result;
}

void Interpreter::CollectGarbage() {
    std::set<PObj> reachable;

    Mark(global_, [&](PObj obj) {
        if (reachable.find(obj) == reachable.end()) {
            reachable.insert(obj);
            return true;
        }

        return false;
    });

    std::vector<std::weak_ptr<Object>> new_heap;
    for (auto wp : heap_) {
        if (wp.expired()) {
            continue;
        }

        auto ptr = wp.lock();

        if (reachable.find(ptr) == reachable.end()) {
            ptr->Reset();
        } else {
            new_heap.emplace_back(ptr);
        }
    }

    heap_ = new_heap;
}

Interpreter::~Interpreter() {
    global_.reset();
    CollectGarbage();
}