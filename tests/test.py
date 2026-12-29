import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXE = ".exe" if os.name == "nt" else ""
OBJ = ".obj" if os.name == "nt" else ".o"
COMPILER = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / ("buhaiolo" + EXE)
CLANG = os.environ.get("CLANG") or "clang"
runs = 0


def run(*args, program=COMPILER, data="", error=None, env=None):
    global runs
    result = subprocess.run(
        [program, *args],
        cwd=ROOT,
        env={**os.environ, **(env or {})},
        input=data,
        capture_output=True,
        encoding="utf-8",
        errors="replace",
        timeout=60,
    )
    expected_code = 1 if error else 0
    if result.returncode != expected_code or (error and error not in result.stderr):
        raise AssertionError(
            f"{result.args!r}\n"
            f"Codice di uscita {result.returncode}, atteso {expected_code}.\n"
            f"Errore atteso {error!r}\n{result.stdout}\n{result.stderr}"
        )
    runs += 1
    return result.stdout


def same(actual, expected):
    if actual != expected:
        raise AssertionError(f"Atteso {expected!r}, ottenuto {actual!r}")


def test_cli():
    same(run("--versione"), "Buhaiolo 0.1.0\n")
    same(run("-e", "maremma impestata 6 * 7"), "42\n")
    same(run("-e", 'boia de "Oh " + "Ale!"'), "Oh Ale!\n")
    same(run("-e", 'boia de "Caratteri & spazi, 100%!"'), "Caratteri & spazi, 100%!\n")

    run("-e", 'maremma impestata! "Un ci siamo!"', error="Maremma impestata! Un ci siamo!")
    run("-e", "2 + 2", error="Comincia con")
    run("-e", "boia de 1\nboia de 2", error="una frase")
    run("--per", "test", "--gnamo", "esempi/ciao.buh", error="solo per compilare")
    run("--per", error="seguito dal valore")


def test_input(work):
    src = work / "inizio.buh"
    for opening in ("alo", "alo'", "alo’", "alò", "o via"):
        src.write_bytes(f'{opening}\nboia de "Si parte!"\ne bona\n'.encode())
        run("--controlla", src)

    src.write_bytes('\ufeffo via\r\ndi "ciao"\r\ne bona'.encode())
    same(run("--gnamo", src), "ciao\n")

    long_line = "vino è buono! " * 2048
    same(run("-e", 'boia de senti("")', data=long_line), long_line + "\n")
    same(run("-e", 'boia de senti("")', data="\n"), "\n")


def test_examples():
    same(run("--alo", "esempi/arezzo.buh"), "3\n2\n1\nAlo, si va in Piazza Grande!\n")
    cantucci = run("--gnamo", "esempi/cantucci.buh")
    same(cantucci.splitlines()[3], "Guai a chi mi tocca questo cantuccio!")

    factorials = run("--gnamo", "esempi/fattoriale.buh")
    same(factorials.splitlines()[-1], "10! = 3628800")

    same(
        run("--gnamo", "esempi/bottega.buh", data="Ale\n-2\n3\n"),
        "O come tu ti chiami? Oh Ale, oggi si mangia il lampredotto!\n"
        "Quanti panini ti preparo? O su, dammi un numero da zero in su! "
        "Si fa 15 euro. La salsa verde ce la metto io.\n",
    )
    same(
        run("--gnamo", "esempi/maremma.buh"),
        "Oggi si mangia lampredotto\nGnamo, si mangia!\nEcco il tuo lampredotto e salsa verde!\n",
    )
    run(
        "--gnamo",
        "esempi/sciagura.buh",
        data="0\n",
        error="sciagura.buh:3: Maremma impestata! O con chi li spartisco i cantucci?",
    )


def test_standalone(work):
    compiler = work / ("buhaiolo" + EXE)
    src = work / "un saluto.buh"
    binary = work / ("un saluto" + EXE)
    shutil.copy2(COMPILER, compiler)
    shutil.copyfile(ROOT / "esempi/ciao.buh", src)

    run(src, program=compiler)
    run(src, program=compiler)  # Ricompila sullo stesso eseguibile.

    renamed = binary.rename(work / ("ciao" + EXE))
    src.unlink()
    same(run(program=renamed, env={"PATH": ""}), "Oh mondo, icche si dice?\n")


def test_linking(work):
    src = work / "espressioni.buh"
    shutil.copyfile(ROOT / "tests/espressioni.buh", src)
    expected = (
        "falso vero vero\n10 2 5\nfalso vero\nvero\nvero\nOhOhOh\n"
        'Che bellino! vero\nvero-42falso 20\n"#"\n\\fine\ngiro 1\ngiro 2\n'
    )

    run("--controlla", src, env={"CLANG": "inesistente"})
    custom = work / "spazi e accènti"
    run("-o", custom, src)
    same(run(program=custom.with_suffix(EXE)), expected)

    ir = src.with_suffix(".ll")
    ir.write_bytes(run("--llvm", src).encode("utf-8"))
    run("--oggetto", src)

    for artifact in (ir, src.with_suffix(OBJ)):
        native = work / ("collegato" + EXE)
        run("-Wno-override-module", artifact, "src/runtime.c", "-o", native, program=CLANG)
        same(run(program=native), expected)


def test_output_protection(work):
    compiler = work / ("buhaiolo" + EXE)
    shutil.copy2(COMPILER, compiler)
    src = work / "buhaiolo.buh"
    shutil.copyfile(ROOT / "esempi/ciao.buh", src)
    run(src, "-o", src, error="cancelli il sorgente")
    run(src, program=compiler, error="cancelli il compilatore")

    src = src.rename(work / "prova.buh")
    occupied = src.with_suffix(EXE)
    occupied.write_bytes(b"da conservare")
    run(src, error="già occupato")
    same(occupied.read_bytes(), b"da conservare")

    run(src, "-o", occupied, "--per", "buhaiolo-none-none", error="non ha creato")
    same(occupied.read_bytes(), b"da conservare")


def test_compile_errors(work):
    src = work / "errore.buh"
    cases = (ROOT / "tests/errori.txt").read_text(encoding="utf-8")
    for case in cases.split("--- ")[1:]:
        message, code = case.split("\n", 1)
        src.write_bytes(code.encode())
        run("--controlla", src, error=message)


def test_runtime_errors(work):
    src = work / "prova.buh"
    cases = [
        ("3 / 0", "Dividere per zero"),
        ("3 % 0", "Il resto"),
        ("9223372036854775807 + 1", "Somma"),
        ("-(-9223372036854775808)", "Differenza"),
        ("9223372036854775807 * 2", "Prodotto"),
        ("-9223372036854775808 / -1", "Quoziente"),
        ('intero("12a")', "Questo un è un intero"),
        ('senti("")', "L'input"),
    ]
    for expression, message in cases:
        src.write_bytes(f"o via\ndi {expression}\ne bona\n".encode())
        run("--gnamo", src, error="prova.buh:2: Maremma impestata! " + message)

    src.write_bytes(b"o via\nmaremma impestata!\ne bona\n")
    run("--gnamo", src, error="prova.buh:2: Maremma impestata!")


def test_values():
    same(
        run("--gnamo", "tests/estremi.buh"),
        "9223372036854775806\n9223372036854775807\n"
        "-9223372036854775807\n-9223372036854775808\n0\n-2 -1\n",
    )
    same(run("--gnamo", "tests/testi.buh"), "rosso bianco rosso!\nrosso\n")


if __name__ == "__main__":
    test_cli()
    test_examples()
    test_values()

    with tempfile.TemporaryDirectory(prefix="buhaiolo e caffè ") as folder:
        work = Path(folder)
        test_input(work)
        test_standalone(work)
        test_linking(work)
        test_output_protection(work)
        test_compile_errors(work)
        test_runtime_errors(work)
        same(list(work.glob(".buhaiolo-*")), [])

    print(f"Buhaiolo, {runs} prove superate.")
