#include <tokenizer.h>
#include <cctype>
#include <cstdio>
#include <istream>
#include <optional>
#include <regex>
#include "error.h"

const auto kSymBeginRe = std::regex("[a-zA-Z<=>*/#]");
const auto kSymRe = std::regex("[a-zA-Z<=>*/#0-9?!-]");
const auto kNumRe = std::regex("[0-9]");

bool SymbolToken::operator==(const SymbolToken&) const {
    return true;
}

bool QuoteToken::operator==(const QuoteToken&) const {
    return true;
}

bool DotToken::operator==(const DotToken&) const {
    return true;
}

bool ConstantToken::operator==(const ConstantToken& other) const {
    return value == other.value;
}

ConstantToken AcceptNum(std::istream* is, std::string& s) {
    int c = is->peek();
    char cc = c;
    if (std::regex_match(&cc, &cc + 1, kNumRe)) {
        s.push_back(is->get());
        return AcceptNum(is, s);
    }

    if (s.empty()) {
        throw SyntaxError("Expected a number, got something else");
    } else {
        return ConstantToken{std::stoll(s)};
    }
}

SymbolToken AcceptSym(std::istream* is, std::string& s) {
    int c = is->peek();
    char cc = c;

    if (s.empty()) {
        if (!std::regex_match(&cc, &cc + 1, kSymBeginRe)) {
            throw SyntaxError("Expected a symbol to begin, got something else");
        }
    } else {
        if (!std::regex_match(&cc, &cc + 1, kSymRe)) {
            return SymbolToken(s);
        }
    }

    s.push_back(is->get());
    return AcceptSym(is, s);
}

Token AcceptPlusMinus(std::istream* is) {
    int pm = is->get();
    int nxt = is->peek();
    char nc = nxt;

    if (pm != '+' && pm != '-') {
        throw SyntaxError("Unexpected symbol");
    }

    if (std::regex_match(&nc, &nc + 1, kNumRe)) {
        std::string s;
        auto res = AcceptNum(is, s);
        if (pm == '-') {
            res.value *= -1;
        }
        return res;
    } else {
        return SymbolToken{std::string(1, pm)};
    }
}

std::optional<Token> AcceptAny(std::istream* is) {
    int c = is->peek();
    char cc = c;
    if (c == EOF) {
        return {};
    }
    if (std::isspace(c)) {
        is->get();
        return AcceptAny(is);
    }
    if (c == '\'') {
        is->get();
        return QuoteToken{};
    }
    if (c == '(') {
        is->get();
        return BracketToken::OPEN;
    }
    if (c == ')') {
        is->get();
        return BracketToken::CLOSE;
    }
    if (c == '.') {
        is->get();
        return DotToken{};
    }
    if (c == '+' || c == '-') {
        return AcceptPlusMinus(is);
    }
    if (std::regex_match(&cc, &cc + 1, kNumRe)) {
        std::string s;
        return AcceptNum(is, s);
    }
    if (std::regex_search(&cc, &cc + 1, kSymBeginRe)) {
        std::string s;
        return AcceptSym(is, s);
    }

    throw SyntaxError(std::string("Unexpected symbol: ") + cc);
}

Tokenizer::Tokenizer(std::istream* is) : is_(is), last_(), start_(true) {
}

void Tokenizer::Next() {
    last_ = AcceptAny(is_);
}

bool Tokenizer::IsEnd() {
    if (start_) {
        Next();
        start_ = false;
    }
    return !last_.has_value();
}

Token Tokenizer::GetToken() {
    if (start_) {
        Next();
        start_ = false;
    }
    return last_.value();
}