#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace buh {

struct Position {
    std::size_t line = 1;
    std::size_t column = 1;
};

struct Error : std::runtime_error {
    Position where;

    Error(Position pos, const std::string& message) : std::runtime_error(message), where(pos) {}
};

enum class Kind { Word, Number, String, Symbol, Newline, End };

struct Token {
    Kind kind = Kind::End;
    std::string text;
    Position pos;
};

enum class Type { Integer, Text, Boolean };

const char* typeName(Type type);

struct Expr {
    enum Form { Atom, Call, Unary, Binary } form;
    Token token;
    std::vector<Expr> args;
};

struct Statement {
    enum Form { Declare, Assign, Print, If, While, Count, Return, Panic } form;
    Token start;
    Token name;
    std::vector<Expr> args;
    std::vector<Statement> body;
    std::vector<Statement> alternative;

    Statement(Form form, Token token) : form(form), start(std::move(token)) {}
};

using Block = std::vector<Statement>;

struct Parameter {
    Token name;
    Type type;
};

struct Function {
    Token name;
    std::vector<Parameter> params;
    Type result;
    Block body;
};

struct Program {
    std::vector<Function> functions;
    Block main;
};

std::vector<Token> lex(const std::string& source);
Program parse(const std::vector<Token>& tokens);
Program parseOne(const std::vector<Token>& tokens);
std::string generate(const Program& program, const std::string& filename);

} // namespace buh
