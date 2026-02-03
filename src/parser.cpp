#include <parser.h>
#include <memory>
#include <variant>
#include "error.h"
#include "object.h"
#include "tokenizer.h"

template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};

template <class... Ts>
Overloaded(Ts...) -> Overloaded<Ts...>;

PObj PostProcessList(PObj obj) {
    PObj next, nnext, nnnext;
    if (obj && Is<Cell>(obj) && Is<Cell>(next = As<Cell>(obj)->GetSecond()) &&
        Is<Dot>(As<Cell>(next)->GetFirst())) {
        nnext = As<Cell>(next)->GetSecond();
        if (!Is<Cell>(nnext)) {
            throw SyntaxError("Not enough arguments to dot");
        }
        nnnext = As<Cell>(nnext)->GetSecond();
        if (nnnext) {
            throw SyntaxError("Too many arguments to dot");
        }

        return std::make_shared<Cell>(As<Cell>(obj)->GetFirst(), As<Cell>(nnext)->GetFirst());
    } else if (obj && Is<Cell>(obj)) {
        return std::make_shared<Cell>(PostProcessList(As<Cell>(obj)->GetFirst()),
                                      PostProcessList(As<Cell>(obj)->GetSecond()));
    } else {
        return obj;
    }
}

PObj Read(Tokenizer* tok, bool inside_list) {
    if (tok->IsEnd()) {
        throw SyntaxError("Unexpected EOF");
    }

    auto t = tok->GetToken();
    tok->Next();

    bool list_closed = false;

    auto res = std::visit(
        Overloaded{
            [&](const SymbolToken& sym) -> PObj { return std::make_shared<Symbol>(sym.name); },
            [&](const QuoteToken&) -> PObj {
                auto val = Read(tok, false);
                return std::make_shared<Cell>(std::make_shared<Symbol>("quote"),
                                              std::make_shared<Cell>(val, nullptr));
            },
            [&](const DotToken&) -> PObj { return std::make_shared<Dot>(); },
            [&](const ConstantToken& c) -> PObj { return std::make_shared<Number>(c.value); },
            [&](const BracketToken& br) -> PObj {
                if (br == BracketToken::CLOSE) {
                    list_closed = true;
                    return nullptr;
                } else {
                    auto res = PostProcessList(Read(tok, true));
                    if (res && Is<Cell>(res) && Is<Dot>(As<Cell>(res)->GetFirst())) {
                        throw SyntaxError("Dot can not be the first element of a list");
                    }
                    return res;
                }
            }},
        t);

    if (inside_list) {
        if (list_closed) {
            return res;
        }
        return std::make_shared<Cell>(res, Read(tok, true));
    }

    if (list_closed) {
        throw SyntaxError("Unexpected closing paren");
    }

    return res;
}
