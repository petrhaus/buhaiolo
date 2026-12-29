#include "buhaiolo.hpp"

#include <string_view>

namespace buh {
namespace {

bool digit(char c) {
    return c >= '0' && c <= '9';
}

bool letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'
           || static_cast<unsigned char>(c) >= 128;
}

// Le colonne contano caratteri UTF-8, gli indici nella sorgente contano byte.
class Lexer {
    const std::string& src;
    std::size_t i = 0;
    Position pos;
    std::vector<Token> tokens;

    char peek() const { return i < src.size() ? src[i] : '\0'; }

    char take() {
        char c = src[i++];
        if ((static_cast<unsigned char>(c) & 0xc0) != 0x80)
            ++pos.column;
        return c;
    }

    void word(Position start) {
        auto begin = i;
        while (letter(peek()) || digit(peek()))
            take();
        std::string name = src.substr(begin, i - begin);

        if ((name == "di" || name == "alo") && peek() == '\'')
            take();
        if (name == "alò" || name == "alo’")
            name = "alo";
        if (name == "dì" || name == "di’")
            name = "di";
        if (name == "sennò")
            name = "senno";
        if (name == "finché" || name == "finchè")
            name = "finche";

        tokens.push_back({Kind::Word, std::move(name), start});
    }

    char escape(Position at) {
        switch (take()) {
            case '"':
                return '"';
            case '\\':
                return '\\';
            case 'n':
                return '\n';
            case 't':
                return '\t';
            case 'r':
                return '\r';
            default:
                throw Error(at, "Dopo la barra usa \\\", \\\\, \\n, \\t o \\r.");
        }
    }

    void stringLiteral(Position start) {
        take();
        std::string value;
        while (i < src.size() && peek() != '\r' && peek() != '\n') {
            Position at = pos;
            char c = take();
            if (c == '"') {
                tokens.push_back({Kind::String, std::move(value), start});
                return;
            }

            if (c == '\\') {
                if (i == src.size())
                    break;
                c = escape(at);
            }
            value += c;
        }
        throw Error(start, "Mancano le virgolette di chiusura.");
    }

    void symbol(Position start) {
        std::string op(1, take());
        if ((op == "-" && peek() == '>')
            || (peek() == '=' && std::string_view("=<>!").find(op) != std::string_view::npos)) {
            op += take();
        } else if (std::string_view("()+-*/%=<>:,!").find(op) == std::string_view::npos) {
            throw Error(start, "Carattere non valido '" + op + "'.");
        }
        tokens.push_back({Kind::Symbol, std::move(op), start});
    }

public:
    explicit Lexer(const std::string& source) : src(source) {}

    std::vector<Token> run() {
        if (src.compare(0, 3, "\xef\xbb\xbf") == 0)
            i = 3;

        while (i < src.size()) {
            Position start = pos;
            char c = peek();
            if (c == ' ' || c == '\t') {
                take();
            } else if (c == '#') {
                while (i < src.size() && peek() != '\n' && peek() != '\r')
                    take();
            } else if (c == '\n' || c == '\r') {
                take();
                if (c == '\r' && peek() == '\n')
                    take();
                tokens.push_back({Kind::Newline, {}, start});
                pos = {pos.line + 1, 1};
            } else if (digit(c)) {
                auto begin = i;
                while (digit(peek()))
                    take();
                tokens.push_back({Kind::Number, src.substr(begin, i - begin), start});
            } else if (letter(c)) {
                word(start);
            } else if (c == '"') {
                stringLiteral(start);
            } else {
                symbol(start);
            }
        }

        tokens.push_back({Kind::End, {}, pos});
        return std::move(tokens);
    }
};

} // namespace

std::vector<Token> lex(const std::string& source) {
    return Lexer(source).run();
}

} // namespace buh
