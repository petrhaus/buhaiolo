---
name: buhaiolo-compilatore
description: Modifica o diagnostica il compilatore nativo di Buhaiolo, la grammatica, il codice LLVM, il runtime C e la compilazione per altre piattaforme. Usala per intervenire sul linguaggio o sulla toolchain.
---

# Compilatore Buhaiolo

Parti dalla radice del progetto. Per un difetto, riduci il caso a un file `.buh` e individua la prima fase in cui il risultato diverge. Usa il binario ricostruito dal sorgente corrente. Una copia nel `PATH` o in `dist/bin` può essere rimasta a una versione precedente.

## Dove intervenire

| Caso | File e verifica |
| --- | --- |
| Parole, simboli, stringhe e posizioni | `src/lexer.cpp`. Gli indici scorrono byte, le colonne contano caratteri UTF-8. |
| Sintassi e precedenza | `src/buhaiolo.hpp` e `src/parser.cpp`. Controlla parole riservate, confini dei blocchi e la modalità `-e` quando pertinente. |
| Tipi, ambiti e codice generato | `src/llvm.cpp`. `--controlla` attraversa anche la generazione dell'IR senza avviare Clang. `--llvm` mostra l'IR. |
| Operazioni native, memoria e input | `src/runtime.c`. Mantieni le firme C allineate alle dichiarazioni LLVM in `src/llvm.cpp`. |
| Opzioni, processi e percorsi | `src/main.cpp` e `src/platform.cpp`. Prova anche percorsi con spazi e caratteri Unicode. |

## Casi delicati

- I testi sono immutabili e usano il conteggio dei riferimenti. Valuta il nuovo valore prima di rilasciare quello vecchio. Verifica autoassegnazione, parametri, ritorni anticipati e variabili locali con `tests/testi.buh` e `tests/espressioni.buh`.
- `e` e `o` valutano il secondo operando solo quando serve. Per controllare i salti usa un ramo che produrrebbe un errore, come `falso e 1 / 0 == 0`.
- `conta` controlla l'estremo prima di avanzare. `tests/estremi.buh` copre i due limiti di 64 bit, la discesa e il caso di estremi uguali.
- Il compilatore incorpora il sorgente del runtime. Ricostruiscilo dopo una modifica a `runtime.c`. Per una destinazione diversa, `--per TRIPLA --oggetto` verifica la generazione del file oggetto. Per verificare il binario completo servono anche il collegamento e l'esecuzione sul sistema compatibile.

## Prove

Per una regola sintattica o di tipo aggiungi il caso negativo a `tests/errori.txt`. Ogni caso inizia con `--- ` seguito dal frammento di diagnostica atteso. Per errori durante l'esecuzione, valori stampati e opzioni usa `tests/test.py`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Se usi Make, `make test` ricostruisce il binario locale ed esegue la stessa suite. Per modifiche di sola forma confronta l'output di `--llvm` prima e dopo, usando lo stesso percorso del sorgente perché compare nell'IR.

Per nuove parole chiave scegli una grafia toscana senza accenti o apostrofi obbligatori. Aggiorna gli esempi pertinenti e il `README.md` mantenendo i comandi indipendenti dalla piattaforma e ogni paragrafo su una sola riga.
