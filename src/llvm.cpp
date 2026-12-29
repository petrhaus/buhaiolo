#include "buhaiolo.hpp"

#include <charconv>
#include <cstdint>
#include <map>
#include <sstream>

namespace buh {
namespace {

using std::string;
using std::to_string;

const char* irType(Type type) {
    switch (type) {
        case Type::Text:
            return "ptr";
        case Type::Boolean:
            return "i1";
        case Type::Integer:
            return "i64";
    }
    throw std::logic_error("Tipo sconosciuto");
}

constexpr auto runtimeDeclarations = R"ir(; Buhaiolo
declare void @bh_start(ptr)
declare i64 @bh_add(i64, i64, i64)
declare i64 @bh_sub(i64, i64, i64)
declare i64 @bh_mul(i64, i64, i64)
declare i64 @bh_div(i64, i64, i64)
declare i64 @bh_mod(i64, i64, i64)
declare ptr @bh_text(ptr, i64)
declare void @bh_retain(ptr)
declare void @bh_release(ptr)
declare void @bh_panic(ptr, i64) noreturn
declare ptr @bh_concat(ptr, ptr)
declare i64 @bh_equal(ptr, ptr)
declare void @bh_print_text(ptr)
declare void @bh_print_int(i64)
declare void @bh_print_bool(i64)
declare void @bh_newline()
declare ptr @bh_read(ptr, i64)
declare i64 @bh_parse(ptr, i64)
declare ptr @bh_format(i64)
declare ptr @bh_bool_text(i64)

)ir";

struct Value {
    Type type;
    string id;

    string typed() const { return string(irType(type)) + " " + id; }
};

struct Variable {
    Type type;
    string slot;
    bool writable;
};

struct Signature {
    const Function& fn;
    string id;
};

void require(Type expected, Type actual, const Token& where) {
    if (expected != actual)
        throw Error(where.pos, string("Qui ci vuole un valore di tipo ") + typeName(expected)
                                   + ", invece hai dato " + typeName(actual) + ".");
}

Value integer(const Token& t, bool negative = false) {
    string literal = (negative ? "-" : "") + t.text;
    std::int64_t n;
    auto end = literal.data() + literal.size();
    auto result = std::from_chars(literal.data(), end, n);
    if (result.ec != std::errc{} || result.ptr != end)
        throw Error(t.pos, "Questo intero non entra in 64 bit.");
    return {Type::Integer, to_string(n)};
}

struct Module {
    std::map<string, Signature> functions;
    std::map<string, string> strings;
    std::ostringstream globals;
    std::ostringstream code;

    string literal(const string& s) {
        if (auto it = strings.find(s); it != strings.end())
            return it->second;

        string id = "@str" + to_string(strings.size());
        strings.emplace(s, id);
        globals << id << " = private unnamed_addr constant [" << s.size() + 1 << " x i8] c\"";
        const char* hex = "0123456789ABCDEF";
        for (unsigned char c : s) {
            if (c >= 32 && c < 127 && c != '"' && c != '\\')
                globals << c;
            else
                globals << '\\' << hex[c >> 4] << hex[c & 15];
        }
        globals << "\\00\"\n";
        return id;
    }
};

class Emitter {
    using Scope = std::map<string, Variable>;

    Module& module;
    const Function* function;
    std::ostringstream slots;
    std::ostringstream code;
    std::size_t next = 0;
    string currentBlock = "entry";
    std::vector<Scope> scopes{1};

    string temp() { return "%v" + to_string(next++); }
    string label() { return "b" + to_string(next++); }
    void emit(const string& s) { code << "  " << s << '\n'; }

    string result(const string& s) {
        string id = temp();
        emit(id + " = " + s);
        return id;
    }

    void mark(const string& name) {
        currentBlock = name;
        code << name << ":\n";
    }

    void jump(const string& dest) { emit("br label %" + dest); }

    void branch(const string& test, const string& yes, const string& no) {
        emit("br i1 " + test + ", label %" + yes + ", label %" + no);
    }

    Variable lookup(const Token& name) const {
        for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
            auto var = it->find(name.text);
            if (var != it->end())
                return var->second;
        }
        throw Error(name.pos,
                    "Nome sconosciuto '" + name.text + "'. Prima dichiaralo con 'piglia'.");
    }

    Value load(const Variable& var) {
        return {var.type, result("load " + string(irType(var.type)) + ", ptr " + var.slot)};
    }

    void store(const Variable& var, const Value& value) {
        emit("store " + value.typed() + ", ptr " + var.slot);
    }

    Variable declare(const Token& name, const Value& value, bool writable = true) {
        Variable var{value.type, temp(), writable};
        if (!scopes.back().emplace(name.text, var).second)
            throw Error(name.pos, "'" + name.text + "' c'è già in questo blocco.");

        // In entry, alloca riserva lo spazio una volta sola anche se la variabile nasce in un
        // ciclo.
        slots << "  " << var.slot << " = alloca " << irType(var.type) << '\n';
        store(var, value);
        return var;
    }

    void release(const Value& value) {
        if (value.type == Type::Text)
            emit("call void @bh_release(ptr " + value.id + ")");
    }

    void cleanup(const Scope& scope) {
        for (const auto& [name, var] : scope) {
            if (var.type == Type::Text)
                release(load(var));
        }
    }

    Value atom(const Token& t) {
        if (t.kind == Kind::Number)
            return integer(t);
        if (t.kind == Kind::String) {
            string ref = module.literal(t.text);
            return {Type::Text, result("call ptr @bh_text(ptr " + ref + ", i64 "
                                       + to_string(t.text.size()) + ")")};
        }
        if (t.text == "vero" || t.text == "falso")
            return {Type::Boolean, t.text == "vero" ? "true" : "false"};

        // Ogni lettura di un testo conserva un riferimento fino al rilascio del temporaneo.
        auto value = load(lookup(t));
        if (value.type == Type::Text)
            emit("call void @bh_retain(ptr " + value.id + ")");
        return value;
    }

    Value builtin(const Expr& expr) {
        const auto& t = expr.token;
        if (expr.args.size() != 1)
            throw Error(t.pos, "'" + t.text + "' vuole un argomento solo.");
        auto x = eval(expr.args[0]);

        if (t.text == "testo") {
            if (x.type == Type::Text)
                return x;
            if (x.type == Type::Boolean) {
                string n = result("zext " + x.typed() + " to i64");
                return {Type::Text, result("call ptr @bh_bool_text(i64 " + n + ")")};
            }
            return {Type::Text, result("call ptr @bh_format(" + x.typed() + ")")};
        }

        require(Type::Text, x.type, expr.args[0].token);
        bool read = t.text == "senti";
        string call = read ? "call ptr @bh_read(" : "call i64 @bh_parse(";
        string id = result(call + x.typed() + ", i64 " + to_string(t.pos.line) + ")");
        release(x);
        return {read ? Type::Text : Type::Integer, id};
    }

    Value call(const Expr& expr) {
        const auto& t = expr.token;
        if (t.text == "senti" || t.text == "intero" || t.text == "testo")
            return builtin(expr);

        auto it = module.functions.find(t.text);
        if (it == module.functions.end())
            throw Error(t.pos, "L'aggeggio '" + t.text + "' non esiste.");

        const auto& sig = it->second;
        if (expr.args.size() != sig.fn.params.size())
            throw Error(t.pos, "Numero di argomenti sbagliato per '" + t.text + "'. Ne servono "
                                   + to_string(sig.fn.params.size()) + ".");

        string args;
        for (std::size_t i = 0; i < expr.args.size(); ++i) {
            auto arg = eval(expr.args[i]);
            require(sig.fn.params[i].type, arg.type, expr.args[i].token);
            if (i)
                args += ", ";
            args += arg.typed();
        }
        return {sig.fn.result,
                result("call " + string(irType(sig.fn.result)) + " " + sig.id + "(" + args + ")")};
    }

    Value unary(const Expr& expr) {
        const auto& t = expr.token;
        const auto& arg = expr.args[0];
        if (t.text == "-" && arg.form == Expr::Atom && arg.token.kind == Kind::Number)
            return integer(arg.token, true);
        auto x = eval(arg);
        if (t.text == "un") {
            require(Type::Boolean, x.type, t);
            return {Type::Boolean, result("xor i1 " + x.id + ", true")};
        }
        require(Type::Integer, x.type, t);
        return {Type::Integer, result("call i64 @bh_sub(i64 0, " + x.typed() + ", i64 "
                                      + to_string(t.pos.line) + ")")};
    }

    Value condition(const Expr& expr) {
        auto value = eval(expr);
        require(Type::Boolean, value.type, expr.token);
        return value;
    }

    Value logical(const Expr& expr) {
        bool isAnd = expr.token.text == "e";
        auto x = condition(expr.args[0]);
        string left = currentBlock;
        string rhs = label();
        string end = label();

        if (isAnd)
            branch(x.id, rhs, end);
        else
            branch(x.id, end, rhs);

        mark(rhs);
        auto y = condition(expr.args[1]);
        string right = currentBlock;
        jump(end);

        mark(end);
        return {Type::Boolean,
                result("phi i1 [ " + x.id + ", %" + left + " ], [ " + y.id + ", %" + right + " ]")};
    }

    Value binary(const Expr& expr) {
        const auto& op = expr.token.text;
        if (op == "e" || op == "o")
            return logical(expr);
        auto x = eval(expr.args[0]);
        auto y = eval(expr.args[1]);
        require(x.type, y.type, expr.token);
        string both = x.typed() + ", " + y.typed();

        if (op == "+" && x.type == Type::Text) {
            string id = result("call ptr @bh_concat(" + both + ")");
            release(x);
            release(y);
            return {Type::Text, id};
        }

        if (op == "==" || op == "!=") {
            string pred = op == "==" ? "eq" : "ne";
            if (x.type == Type::Text) {
                string id = result("call i64 @bh_equal(" + both + ")");
                release(x);
                release(y);
                return {Type::Boolean, result("icmp " + pred + " i64 " + id + ", 1")};
            }
            return {Type::Boolean, result("icmp " + pred + " " + x.typed() + ", " + y.id)};
        }
        require(Type::Integer, x.type, expr.token);

        static const std::map<string, string> predicates = {
            {"<", "slt"}, {">", "sgt"}, {"<=", "sle"}, {">=", "sge"}};
        if (auto pred = predicates.find(op); pred != predicates.end())
            return {Type::Boolean, result("icmp " + pred->second + " " + x.typed() + ", " + y.id)};

        static const std::map<string, string> ops = {
            {"+", "add"}, {"-", "sub"}, {"*", "mul"}, {"/", "div"}, {"%", "mod"}};
        return {Type::Integer, result("call i64 @bh_" + ops.at(op) + "(" + both + ", i64 "
                                      + to_string(expr.token.pos.line) + ")")};
    }

    Value eval(const Expr& expr) {
        switch (expr.form) {
            case Expr::Atom:
                return atom(expr.token);
            case Expr::Call:
                return call(expr);
            case Expr::Unary:
                return unary(expr);
            case Expr::Binary:
                return binary(expr);
        }
        throw std::logic_error("Espressione sconosciuta");
    }

    void print(const Statement& stmt) {
        std::vector<Value> values;
        for (const auto& arg : stmt.args)
            values.push_back(eval(arg));

        for (const auto& v : values) {
            switch (v.type) {
                case Type::Text:
                    emit("call void @bh_print_text(" + v.typed() + ")");
                    release(v);
                    break;
                case Type::Integer:
                    emit("call void @bh_print_int(" + v.typed() + ")");
                    break;
                case Type::Boolean: {
                    auto n = result("zext " + v.typed() + " to i64");
                    emit("call void @bh_print_bool(i64 " + n + ")");
                    break;
                }
            }
        }
        emit("call void @bh_newline()");
    }

    bool block(const Block& statements) {
        bool terminated = false;
        for (const auto& stmt : statements) {
            if (terminated)
                throw Error(stmt.start.pos, "Qui un ci si arriva, il blocco è già finito.");
            terminated = statement(stmt);
        }
        if (!terminated)
            cleanup(scopes.back());
        return terminated;
    }

    bool nested(const Block& body) {
        scopes.emplace_back();
        bool terminated = block(body);
        scopes.pop_back();
        return terminated;
    }

    bool conditional(const Statement& stmt) {
        auto test = condition(stmt.args[0]);
        string yes = label();
        string no = label();
        string end = label();
        branch(test.id, yes, no);

        mark(yes);
        bool yesTerminates = nested(stmt.body);
        if (!yesTerminates)
            jump(end);

        mark(no);
        bool noTerminates = nested(stmt.alternative);
        if (!noTerminates)
            jump(end);

        if (yesTerminates && noTerminates)
            return true;

        mark(end);
        return false;
    }

    void loop(const Statement& stmt) {
        string test = label();
        string body = label();
        string end = label();
        jump(test);

        mark(test);
        auto cond = condition(stmt.args[0]);
        branch(cond.id, body, end);

        mark(body);
        if (!nested(stmt.body))
            jump(test);

        mark(end);
    }

    bool count(const Statement& stmt) {
        auto first = eval(stmt.args[0]);
        auto last = eval(stmt.args[1]);
        require(Type::Integer, first.type, stmt.args[0].token);
        require(Type::Integer, last.type, stmt.args[1].token);
        scopes.emplace_back();
        auto index = declare(stmt.name, first, false);

        string up = result("icmp sle " + first.typed() + ", " + last.id);
        string step = result("select i1 " + up + ", i64 1, i64 -1");
        string body = label();
        jump(body);

        mark(body);
        bool terminated = block(stmt.body);
        scopes.pop_back();
        if (terminated)
            return true;

        // Fermarsi prima dell'incremento evita overflow agli estremi di int64.
        auto now = load(index);
        string done = result("icmp eq " + now.typed() + ", " + last.id);
        string advance = label();
        string end = label();
        branch(done, end, advance);

        mark(advance);
        store(index, {Type::Integer, result("add i64 " + now.id + ", " + step)});
        jump(body);

        mark(end);
        return false;
    }

    bool statement(const Statement& stmt) {
        switch (stmt.form) {
            case Statement::Declare:
                declare(stmt.name, eval(stmt.args[0]));
                break;
            case Statement::Assign: {
                auto var = lookup(stmt.name);
                if (!var.writable)
                    throw Error(stmt.name.pos, "Il contatore lo cambia 'conta' da sé.");
                auto value = eval(stmt.args[0]);
                require(var.type, value.type, stmt.name);
                if (var.type == Type::Text)
                    release(load(var));
                store(var, value);
                break;
            }
            case Statement::Print:
                print(stmt);
                break;
            case Statement::Panic: {
                string message = "null";
                if (!stmt.args.empty()) {
                    auto value = eval(stmt.args[0]);
                    require(Type::Text, value.type, stmt.args[0].token);
                    message = value.id;
                }
                emit("call void @bh_panic(ptr " + message + ", i64 "
                     + to_string(stmt.start.pos.line) + ")");
                emit("unreachable");
                return true;
            }
            case Statement::If:
                return conditional(stmt);
            case Statement::While:
                loop(stmt);
                break;
            case Statement::Count:
                return count(stmt);
            case Statement::Return: {
                if (!function)
                    throw Error(stmt.start.pos, "'ridai' si usa solo dentro un aggeggio.");
                auto value = eval(stmt.args[0]);
                require(function->result, value.type, stmt.start);
                for (const auto& scope : scopes)
                    cleanup(scope);
                emit("ret " + value.typed());
                return true;
            }
        }
        return false;
    }

public:
    Emitter(Module& module, const Function* fn) : module(module), function(fn) {}

    void run(const Block& body, const string& filename) {
        if (function) {
            const auto& sig = module.functions.at(function->name.text);
            module.code << "define internal " << irType(function->result) << " " << sig.id << "(";
            for (std::size_t n = 0; n < function->params.size(); ++n) {
                const auto& p = function->params[n];
                Value arg{p.type, "%arg" + to_string(n)};
                if (n)
                    module.code << ", ";
                module.code << arg.typed();
                declare(p.name, arg);
            }
            module.code << ") {\n";
            if (!block(body))
                throw Error(function->name.pos, "L'aggeggio '" + function->name.text
                                                    + "' deve usare 'ridai' in ogni ramo.");
        } else {
            module.code << "define i32 @main() {\n";
            emit("call void @bh_start(ptr " + module.literal(filename) + ")");
            if (!block(body))
                emit("ret i32 0");
        }

        module.code << "entry:\n" << slots.str() << code.str() << "}\n\n";
    }
};

} // namespace

std::string generate(const Program& program, const std::string& filename) {
    Module module;

    // La ricorsione reciproca richiede che tutte le firme siano note prima dei corpi.
    for (const auto& fn : program.functions) {
        Signature sig{fn, "@fn" + to_string(module.functions.size())};
        if (!module.functions.emplace(fn.name.text, sig).second)
            throw Error(fn.name.pos, "C'è già un aggeggio chiamato '" + fn.name.text + "'.");
    }

    for (const auto& fn : program.functions)
        Emitter(module, &fn).run(fn.body, filename);
    Emitter(module, nullptr).run(program.main, filename);

    return runtimeDeclarations + module.globals.str() + "\n" + module.code.str();
}

} // namespace buh
