#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

class Object;
class Interpreter;
class Environment;

using LispFn =
    std::function<std::shared_ptr<Object>(std::shared_ptr<Environment>, std::shared_ptr<Object>)>;

class Interpreter {
    std::shared_ptr<Environment> global_;

    std::vector<std::weak_ptr<Object>> heap_;

    void AddBuiltin(const std::string &name, LispFn fn);
    void AddLispBuiltin(const std::string &name, const std::string &body);
    void AddNumericListBuiltin(const std::string &name, std::function<bool(int64_t, int64_t)> fn);

    void DefineBasicBuiltins();
    void DefineNumBuiltins();
    void DefineBoolBuiltins();
    void DefineListBuiltins();

    void CollectGarbage();

public:
    Interpreter();

    template <typename T, typename... Args>
    std::shared_ptr<T> AllocObject(Args... args) {
        static_assert(std::is_base_of_v<Object, T>, "An allocated value must be of type Object");

        auto res = std::make_shared<T>(args...);
        heap_.emplace_back(res);

        return res;
    }

    std::shared_ptr<Object> RunEval(const std::string &);
    std::string Run(const std::string &);

    ~Interpreter();
};
