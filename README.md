# Buhaiolo 0.1.0

Buhaiolo è un linguaggio di programmazione in toscano. Compila i file `.buh` in eseguibili nativi tramite LLVM e Clang.

```text
alo
    piglia nome = senti("O come tu ti chiami? ")
    boia de "Oh ", nome, ", icche si dice?"
e bona
```

`alo` e `o via` aprono il programma. `e bona` lo chiude. Le parole chiave si scrivono senza accenti né apostrofi.

## Compilazione e installazione

Per compilare Buhaiolo servono CMake 3.20 o successivo e un compilatore C++17. Per generare gli eseguibili servono Clang con supporto ai puntatori opachi di LLVM, un linker e le librerie di sviluppo C.

I test richiedono Python 3.8 o successivo. Se vuoi escluderli, aggiungi `-DBUILD_TESTING=OFF` al primo comando.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake --build build --config Release --target demo
```

Per eseguire i test e installare il compilatore nella cartella `dist` usa i comandi seguenti.

```sh
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist
```

Aggiungi `dist/bin` al `PATH` per usare `buhaiolo` da qualsiasi cartella. Su un sistema compatibile puoi distribuire il solo eseguibile del tuo programma.

## Uso

```sh
buhaiolo -e "maremma impestata 6 * 7"
```

Il risultato è `42`. L'opzione `-e` accetta una sola istruzione che inizi con `maremma impestata` o `boia de`.

| Comando | Risultato |
| --- | --- |
| `buhaiolo esempi/ciao.buh` | Crea l'eseguibile accanto al sorgente. |
| `buhaiolo esempi/ciao.buh -o saluto` | Assegna all'eseguibile il nome `saluto`. |
| `buhaiolo --alo esempi/arezzo.buh` | Compila in una cartella temporanea ed esegue il programma. |
| `buhaiolo --controlla esempi/bottega.buh` | Verifica sintassi, nomi e tipi senza invocare Clang. |
| `buhaiolo --llvm esempi/fattoriale.buh` | Stampa il codice LLVM. |
| `buhaiolo --aiuto` | Elenca le opzioni. |

`--gnamo` e `--esegui` sono sinonimi di `--alo`. Per scegliere una specifica installazione di Clang, imposta la variabile d'ambiente `CLANG` sul percorso dell'eseguibile.

## Sintassi

Scrivi il sorgente in UTF-8, con un'istruzione per riga. I nomi distinguono maiuscole e minuscole. Un commento inizia con `#` e termina a fine riga.

### Variabili e tipi

`piglia` dichiara una variabile e ne ricava il tipo dal valore iniziale. Con `=` puoi cambiarne il valore mantenendo lo stesso tipo. Una variabile dichiarata in un blocco resta visibile fino alla fine del blocco.

```text
o via
    piglia vino = "rosso"
    piglia fiasco = vino
    vino = "bianco"

    di fiasco  # stampa rosso
e bona
```

Le due variabili condividono il testo `"rosso"`. Quando riassegni `vino`, `fiasco` conserva il testo originale. Il runtime lo libera dopo l'ultimo utilizzo.

| Tipo | Esempio | Operazioni |
| --- | --- | --- |
| `intero` | `-12` | Aritmetica con segno a 64 bit. La divisione tronca verso zero. |
| `testo` | `"lampredotto"` | `+` concatena due testi. `==` confronta i byte. |
| `logico` | `vero`, `falso` | `un` nega una condizione. `e` e `o` valutano il secondo operando solo se serve. |

Gli operatori, in ordine di precedenza decrescente, sono `-` unario e `un`, `* / %`, `+ -`, `< <= > >=`, `== !=`, `e`, `o`. Puoi usare le parentesi per cambiare l'ordine.

### Lettura e stampa

`senti("Quanti? ")` mostra la domanda e legge una riga di testo. `intero("42")` restituisce il numero `42` e `testo(42)` restituisce la stringa `"42"`.

`di`, `boia de` e `maremma impestata` stampano una riga. Separa gli argomenti con una virgola e inserisci gli spazi nel testo. Le sequenze di escape sono `\"`, `\\`, `\n`, `\r` e `\t`.

### Condizioni e cicli

```text
alo
    conta rimasti da 4 a 1
        bada se rimasti == 1
            boia de "Guai a chi mi tocca questo cantuccio!"
        senno
            di "Ci restano ", rimasti, " cantucci."
        basta
    basta
e bona
```

`conta` include i due estremi e sceglie il verso del conteggio. `bada se` esegue il primo blocco quando la condizione è vera. Il ramo `senno` è facoltativo. Per ripetere un blocco finché una condizione è vera, usa `finche`. Chiudi ogni blocco con `basta`.

### Funzioni ed errori

Definisci le funzioni con `aggeggio` prima di `alo` o `o via`. Indica il tipo di ogni parametro e del risultato. Ogni ramo deve restituire un valore con `ridai` oppure interrompere il programma.

```text
aggeggio spartisci(cantucci: intero, amici: intero) -> intero
    bada se amici <= 0
        maremma impestata! "O con chi li spartisco i cantucci?"
    basta

    ridai cantucci / amici
basta

alo
    piglia quanti = intero(senti("Quanti amici ci sono a tavola? "))
    boia de "A testa ci toccano ", spartisci(12, quanti)
e bona
```

In [sciagura.buh](esempi/sciagura.buh), con `3` amici ottieni quattro cantucci a testa. Con `0` il programma esegue `maremma impestata!`. Il punto esclamativo indica un errore fatale. Buhaiolo scrive il messaggio, il file e la riga su `stderr` ed esce con codice `1`.

La divisione per zero e i risultati fuori dall'intervallo degli interi a 64 bit interrompono il programma.

## Compilazione per un altro sistema

Per impostazione predefinita Clang compila per il sistema locale. Sostituisci `TRIPLA` con la destinazione riconosciuta da Clang e `CARTELLA` con la radice degli header e delle librerie di destinazione. Se Clang li trova da solo, ometti `--radice CARTELLA`.

```sh
buhaiolo --per TRIPLA --radice CARTELLA esempi/ciao.buh -o saluto
```

Se il linker o le librerie della destinazione non sono disponibili, puoi generare il solo file oggetto.

```sh
buhaiolo --per TRIPLA --oggetto esempi/ciao.buh
```

Per ottenere l'eseguibile, collega il file oggetto al [runtime C](src/runtime.c) compilato per la stessa destinazione. L'installazione copia il sorgente del runtime in `dist/share/buhaiolo/runtime.c`.

## Skill per Codex

[AGENTS.md](AGENTS.md) indica quale skill usare nel progetto. [`$buhaiolo`](skills/buhaiolo/SKILL.md) aiuta a scrivere e correggere programmi `.buh`. [`$buhaiolo-compilatore`](skills/buhaiolo-compilatore/SKILL.md) riguarda grammatica, LLVM, runtime e test.

Per installare le due skill in un altro progetto, sostituisci `PROGETTO` con il suo percorso. Il comando usa la configurazione CMake già creata in `build`.

```sh
cmake --install build --component skills --prefix PROGETTO/.agents
```
