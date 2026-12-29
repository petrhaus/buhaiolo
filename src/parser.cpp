#include "buhaiolo.hpp"

#include <string_view>
#include <unordered_set>

namespace buh {

const char* typeName(Type type) {
    switch (type) {
        case Type::Text:
            return "testo";
        case Type::Boolean:
            return "logico";
        case Type::Integer:
            return "intero";
    }
    throw std::logic_error("Tipo sconosciuto");
}

namespace {

bool reserved(const std::string& word) {
    static const std::unordered_set<std::string> words = {
        "aggeggio", "ridai",  "piglia", "di",     "bada",  "se",      "senno",
        "finche",   "conta",  "basta",  "vero",   "falso", "un",      "e",
        "o",        "intero", "testo",  "logico", "senti", "maremma", "boia"};
    return words.count(word) != 0;
}

int precedence(const Token& t) {
    if (t.kind != Kind::Word && t.kind != Kind::Symbol)
        return 0;
    const auto& op = t.text;
    if (op == "o")
        return 1;
    if (op == "e")
        return 2;
    if (op == "==" || op == "!=")
        return 3;
    if (op == "<" || op == ">" || op == "<=" || op == ">=")
        return 4;
    if (op == "+" || op == "-")
        return 5;
    if (op == "*" || op == "/" || op == "%")
        return 6;
    return 0;
}

class Parser {
    const std::vector<Token>& tokens;
    std::size_t i = 0;

    const Token& current() const { return tokens[i]; }

    Token take() { return tokens[i++]; }

    bool at(std::string_view word) const {
        return (current().kind == Kind::Word || current().kind == Kind::Symbol)
               && current().text == word;
    }

    bool match(std::string_view word) {
        if (!at(word))
            return false;
        ++i;
        return true;
    }

    void expect(const std::string& word) {
        if (!match(word))
            throw Error(current().pos, "Qui ci voleva '" + word + "'.");
    }

    void skipLines() {
        while (current().kind == Kind::Newline)
            ++i;
    }

    void line() {
        if (current().kind == Kind::End)
            return;
        if (current().kind != Kind::Newline)
            throw Error(current().pos, "Scrivi una sola istruzione per riga.");
        skipLines();
    }

    Token name() {
        if (current().kind != Kind::Word)
            throw Error(current().pos, "Qui ci vuole un nome.");
        if (reserved(current().text))
            throw Error(current().pos, "'" + current().text + "' è una parola riservata.");
        return take();
    }

    Type type() {
        if (match("intero"))
            return Type::Integer;
        if (match("testo"))
            return Type::Text;
        if (match("logico"))
            return Type::Boolean;
        throw Error(current().pos, "Scegli un tipo fra intero, testo e logico.");
    }

    Expr primary() {
        if (match("(")) {
            auto expr = expression();
            expect(")");
            return expr;
        }
        if (at("-") || at("un")) {
            auto op = take();
            Expr expr{Expr::Unary, op, {}};
            expr.args.push_back(primary());
            return expr;
        }
        if (current().kind == Kind::String || current().kind == Kind::Number || at("vero")
            || at("falso")) {
            return {Expr::Atom, take(), {}};
        }
        if (current().kind != Kind::Word)
            throw Error(current().pos, "Qui manca un'espressione.");

        bool builtin = at("senti") || at("intero") || at("testo");
        auto id = builtin ? take() : name();
        if (!at("(") && !builtin)
            return {Expr::Atom, id, {}};

        expect("(");
        Expr expr{Expr::Call, id, {}};
        if (!at(")")) {
            do {
                expr.args.push_back(expression());
            } while (match(","));
        }
        expect(")");
        return expr;
    }

    Expr expression(int minPrecedence = 1) {
        auto left = primary();
        while (precedence(current()) >= minPrecedence) {
            auto op = take();
            Expr expr{Expr::Binary, op, {}};
            expr.args.push_back(std::move(left));
            expr.args.push_back(expression(precedence(op) + 1));
            left = std::move(expr);
        }
        return left;
    }

    Block block() {
        Block result;
        while (current().kind != Kind::End && !at("basta") && !at("senno") && !at("e")) {
            result.push_back(statement());
        }
        return result;
    }

    Statement controlFlow(Statement::Form form) {
        Statement stmt(form, take());
        if (form == Statement::If)
            expect("se");

        if (form == Statement::Count) {
            stmt.name = name();
            expect("da");
            stmt.args.push_back(expression());
            expect("a");
        }
        stmt.args.push_back(expression());
        line();

        stmt.body = block();
        if (form == Statement::If && match("senno")) {
            line();
            stmt.alternative = block();
        }
        expect("basta");
        line();
        return stmt;
    }

    Statement output() {
        auto start = take();
        if (start.text == "maremma") {
            expect("impestata");
            if (match("!")) {
                Statement panic(Statement::Panic, start);
                if (current().kind != Kind::Newline && current().kind != Kind::End)
                    panic.args.push_back(expression());
                line();
                return panic;
            }
        } else if (start.text == "boia" && !match("dé") && !match("dè")) {
            expect("de");
        }

        Statement print(Statement::Print, start);
        do {
            print.args.push_back(expression());
        } while (match(","));
        line();
        return print;
    }

    Statement statement() {
        if (at("bada"))
            return controlFlow(Statement::If);
        if (at("finche"))
            return controlFlow(Statement::While);
        if (at("conta"))
            return controlFlow(Statement::Count);
        if (at("di") || at("maremma") || at("boia"))
            return output();

        auto start = current();
        if (match("ridai")) {
            Statement stmt(Statement::Return, start);
            stmt.args.push_back(expression());
            line();
            return stmt;
        }

        auto form = match("piglia") ? Statement::Declare : Statement::Assign;
        Statement stmt(form, start);
        stmt.name = name();
        if (form == Statement::Assign && !at("=")) {
            throw Error(start.pos, "Dopo '" + start.text + "' manca '='. Per stampare usa 'di'.");
        }

        expect("=");
        stmt.args.push_back(expression());
        line();
        return stmt;
    }

    Function function() {
        Function fn;
        fn.name = name();
        expect("(");
        if (!at(")")) {
            do {
                auto id = name();
                expect(":");
                fn.params.push_back({id, type()});
            } while (match(","));
        }
        expect(")");
        expect("->");
        fn.result = type();
        line();

        fn.body = block();
        expect("basta");
        line();
        return fn;
    }

public:
    explicit Parser(const std::vector<Token>& tokens) : tokens(tokens) {}

    Program one() {
        skipLines();
        if (!at("maremma") && !at("boia"))
            throw Error(current().pos, "Comincia con 'maremma impestata' o 'boia de'.");
        Program program;
        program.main.push_back(statement());
        if (current().kind != Kind::End)
            throw Error(current().pos, "Con -e si lancia una frase per volta.");
        return program;
    }

    Program run() {
        Program program;
        skipLines();
        while (match("aggeggio"))
            program.functions.push_back(function());

        if (!match("alo") && (!match("o") || !match("via")))
            throw Error(current().pos, "Si comincia con 'alo' oppure 'o via'.");
        line();
        program.main = block();

        if (!match("e") || !match("bona"))
            throw Error(current().pos, "Per chiudere il programma scrivi 'e bona'.");
        line();
        if (current().kind != Kind::End)
            throw Error(current().pos, "Sposta questa istruzione prima di 'e bona'.");
        return program;
    }
};

} // namespace

Program parse(const std::vector<Token>& tokens) {
    return Parser(tokens).run();
}

Program parseOne(const std::vector<Token>& tokens) {
    return Parser(tokens).one();
}

} // namespace buh
