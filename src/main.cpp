#include "buhaiolo.hpp"
#include "platform.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
namespace fs = std::filesystem;
using std::string;

const unsigned char runtime[] = {
#include "runtime.inc"
};

constexpr auto version = "Buhaiolo 0.1.0";

void printHelp() {
    std::cout << version << R"(

  buhaiolo [opzioni] programma.buh
  buhaiolo -e "maremma impestata 6 * 7"

  -o FILE            Nome del file di uscita
  -e FRASE           Esegue una frase che inizia con "maremma impestata" o "boia de"
  --alo, --gnamo     Compila ed esegue il programma in una cartella temporanea
  --controlla        Verifica sintassi, tipi e nomi
  --llvm             Stampa il codice LLVM
  --oggetto, -c      Genera un file oggetto senza il runtime
  --per TRIPLA       Seleziona la destinazione di Clang
  --radice CARTELLA  Indica dove cercare gli header e le librerie della destinazione
  -h, --aiuto        Mostra questa guida
  --versione         Mostra la versione

Senza opzioni, il compilatore salva l'eseguibile accanto al sorgente.
)";
}

enum class Mode { Build, Run, Check, LLVM, Object };

struct Options {
    Mode mode = Mode::Build;
    fs::path input;
    fs::path output;
    string target;
    string sysroot;
    bool inlineExpression = false;
};

Mode parseMode(const string& flag) {
    if (flag == "--alo" || flag == "--gnamo" || flag == "--esegui")
        return Mode::Run;
    if (flag == "--controlla")
        return Mode::Check;
    if (flag == "--oggetto" || flag == "-c")
        return Mode::Object;
    if (flag == "--llvm")
        return Mode::LLVM;

    throw std::runtime_error("Opzione sconosciuta '" + flag + "'. Prova --aiuto.");
}

Options parseOptions(const std::vector<string>& args) {
    Options opts;
    if (args.size() > 1 && args[1] == "-e") {
        if (args.size() != 3)
            throw std::runtime_error(R"(Prova buhaiolo -e "maremma impestata 6 * 7".)");

        opts.mode = Mode::Run;
        opts.input = "<al volo>";
        opts.inlineExpression = true;
        return opts;
    }

    bool flags = true;
    for (std::size_t i = 1; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (!flags || arg.empty() || arg.front() != '-') {
            if (!opts.input.empty())
                throw std::runtime_error("Un sorgente per volta, via.");
            opts.input = fs::u8path(arg);
        } else if (arg == "--") {
            flags = false;
        } else if (arg == "--aiuto" || arg == "-h" || arg == "--help") {
            printHelp();
            std::exit(0);
        } else if (arg == "--versione" || arg == "--version") {
            std::cout << version << '\n';
            std::exit(0);
        } else if (arg == "-o") {
            if (++i == args.size() || !opts.output.empty() || args[i].empty())
                throw std::runtime_error("Usa '-o' una volta sola, seguito dal nome del file.");
            opts.output = fs::u8path(args[i]);
        } else if (arg == "--per" || arg == "--target" || arg == "--radice" || arg == "--sysroot") {
            string& value = (arg == "--per" || arg == "--target") ? opts.target : opts.sysroot;
            if (++i == args.size() || !value.empty() || args[i].empty())
                throw std::runtime_error("Usa '" + arg + "' una volta sola, seguito dal valore.");
            value = args[i];
        } else {
            if (opts.mode != Mode::Build)
                throw std::runtime_error("Scegli una sola modalità di compilazione.");
            opts.mode = parseMode(arg);
        }
    }

    if (opts.input.empty())
        throw std::runtime_error("Manca il sorgente. Prova --aiuto.");

    bool producesFile = opts.mode == Mode::Build || opts.mode == Mode::Object;
    if (!producesFile && (!opts.output.empty() || !opts.target.empty() || !opts.sysroot.empty()))
        throw std::runtime_error("Usa '-o', '--per' e '--radice' solo per compilare un file.");

    return opts;
}

class Workspace {
public:
    fs::path dir;
    explicit Workspace(const fs::path& parent) : dir(host::makeTempDir(parent)) {}
    ~Workspace() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
};

void writeFile(const fs::path& path, const char* data, std::size_t size) {
    std::ofstream file(path, std::ios::binary);
    file.write(data, static_cast<std::streamsize>(size));
    file.close();
    if (!file)
        throw std::runtime_error("Non riesco a scrivere " + path.u8string());
}

bool windowsTarget(const string& target) {
    if (!target.empty())
        return target.find("windows") != string::npos || target.find("mingw") != string::npos
               || target.find("win32") != string::npos;
#ifdef _WIN32
    return true;
#else
    return false;
#endif
}

string outputSuffix(const Options& opts) {
    bool windows = windowsTarget(opts.target);
    if (opts.mode == Mode::Object)
        return windows ? ".obj" : ".o";
    return windows ? ".exe" : "";
}

fs::path outputPath(const Options& opts, const string& suffix) {
    if (!opts.output.empty()) {
        auto output = opts.output;
        if (suffix == ".exe" && output.extension().empty())
            output += suffix;
        return output;
    }

    auto output = opts.input;
    if (output.extension() == ".buh")
        output.replace_extension(suffix);
    else
        output += suffix.empty() ? ".out" : suffix;
    return output;
}

void checkOutput(const Options& opts, const fs::path& output, const fs::path& compiler) {
    if (!fs::exists(output))
        return;

    if (fs::equivalent(output, opts.input))
        throw std::runtime_error("Così cancelli il sorgente. Scegli un altro nome con '-o'.");

    std::error_code ec;
    if (fs::equivalent(output, compiler, ec))
        throw std::runtime_error("Così cancelli il compilatore. Scegli un altro nome con '-o'.");

    bool defaultBinary = opts.output.empty() && opts.mode == Mode::Build;
    if (!fs::is_regular_file(output) || (defaultBinary && !host::executable(output)))
        throw std::runtime_error("Il percorso è già occupato. Scegline un altro con '-o'.");
}

int compile(const Options& opts, const string& ir, const fs::path& compiler) {
    const bool execute = opts.mode == Mode::Run;
    const auto suffix = outputSuffix(opts);
    const auto output = outputPath(opts, suffix);
    if (!execute)
        checkOutput(opts, output, compiler);

    // Per sostituire il file in modo atomico, la cartella temporanea deve stare sullo stesso
    // volume.
    const auto parent = execute ? fs::temp_directory_path() : fs::absolute(output).parent_path();
    Workspace work(parent);
    const auto ll = work.dir / "programma.ll";
    const auto binary = work.dir / ("programma" + suffix);
    writeFile(ll, ir.data(), ir.size());

    std::vector<string> args{host::clangPath(), "-O2", "-Wno-override-module"};
    if (!opts.target.empty())
        args.push_back("--target=" + opts.target);
    if (!opts.sysroot.empty())
        args.push_back("--sysroot=" + opts.sysroot);
    args.push_back(ll.u8string());

    if (opts.mode == Mode::Object) {
        args.push_back("-c");
    } else {
        const auto source = work.dir / "runtime.c";
        writeFile(source, reinterpret_cast<const char*>(runtime), sizeof runtime);
        args.push_back(source.u8string());
    }

    args.insert(args.end(), {"-o", binary.u8string()});
    if (host::run(args) != 0)
        throw std::runtime_error(
            "Clang non ha creato il file. Controlla la destinazione e le librerie.");

    if (execute)
        return host::run({binary.u8string()});

    fs::rename(binary, output);
    return 0;
}

void diagnostic(const string& filename, const string& source, const buh::Error& e) {
    std::cerr << filename << ':' << e.where.line << ':' << e.where.column << ": " << e.what()
              << '\n';

    std::size_t start = source.compare(0, 3, "\xef\xbb\xbf") == 0 ? 3 : 0;
    for (std::size_t n = 1; n < e.where.line; ++n) {
        auto end = source.find_first_of("\r\n", start);
        if (end == string::npos)
            return;
        start = end + 1;
        if (source[end] == '\r' && start < source.size() && source[start] == '\n')
            ++start;
    }

    string line = source.substr(start, source.find_first_of("\r\n", start) - start);
    if (line.empty())
        return;

    std::cerr << line << '\n';
    std::size_t column = 1;
    for (unsigned char c : line) {
        if (column == e.where.column)
            break;
        if ((c & 0xc0) != 0x80) {
            std::cerr << (c == '\t' ? '\t' : ' ');
            ++column;
        }
    }
    std::cerr << "^\n";
}

string readSource(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input || !fs::is_regular_file(path))
        throw std::runtime_error("Non riesco a leggere " + path.u8string());

    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

int runCompiler(const std::vector<string>& args) {
    if (args.size() == 1) {
        printHelp();
        return 0;
    }

    const auto opts = parseOptions(args);
    const auto filename = opts.input.u8string();
    const auto source = opts.inlineExpression ? args[2] : readSource(opts.input);

    try {
        auto tokens = buh::lex(source);
        auto program = opts.inlineExpression ? buh::parseOne(tokens) : buh::parse(tokens);
        auto ir = buh::generate(program, filename);

        if (opts.mode == Mode::Check)
            return 0;
        if (opts.mode == Mode::LLVM) {
            std::cout << ir;
            return 0;
        }
        return compile(opts, ir, fs::u8path(args[0]));
    } catch (const buh::Error& e) {
        diagnostic(filename, source, e);
        return 1;
    }
}

} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** native) {
#else
int main(int argc, char** native) {
#endif
    try {
        std::vector<string> argv;
        for (int i = 0; i < argc; ++i)
            argv.push_back(fs::path(native[i]).u8string());
        return runCompiler(argv);
    } catch (const std::exception& e) {
        std::cerr << "buhaiolo: " << e.what() << '\n';
        return 1;
    }
}
