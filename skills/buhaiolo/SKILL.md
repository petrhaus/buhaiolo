---
name: buhaiolo
description: Scrivi, spiega, compila o correggi programmi in Buhaiolo. Usala per i file .buh, per tradurre un algoritmo in toscano e per capire gli errori di un programma.
---

# Programmare in Buhaiolo

Salva il sorgente in UTF-8. Scrivi una sola istruzione per riga e indenta i blocchi di quattro spazi. Usa parole chiave senza accenti o apostrofi. Conserva `alo` oppure `o via` se il file ha già una delle due aperture.

```buh
aggeggio spartisci(cantucci: intero, amici: intero) -> intero
    bada se amici <= 0
        maremma impestata! "O con chi li spartisco?"
    basta

    ridai cantucci / amici
basta

alo
    piglia amici = intero(senti("Quanti siamo? "))
    piglia porzione = spartisci(17, amici)
    boia de "A testa ", porzione, ", da parte ", 17 % amici
e bona
```

## Regole che cambiano il risultato

- Definisci le funzioni con `aggeggio` prima del programma. Specifica i tipi dei parametri e del risultato. Ogni ramo deve arrivare a `ridai` o a un errore fatale.
- `piglia` deduce il tipo. Puoi riassegnare la variabile con `=` e riutilizzare i testi dopo averli passati a una funzione. La memoria è automatica.
- I tipi sono `intero` con segno a 64 bit, `testo` e `logico`. `senti` restituisce testo. Usa `intero(...)` per leggere numeri e `testo(...)` per concatenarli con `+`. La divisione intera tronca verso zero.
- `di`, `boia de` e `maremma impestata` stampano una riga senza aggiungere spazi fra gli argomenti. `maremma impestata!` termina con codice 1 e un messaggio su `stderr`.
- `bada se` e `finche` richiedono un valore logico. Usa `vero`, `falso`, `un`, `e`, `o`. Il ramo `senno` è facoltativo. Chiudi ogni blocco con `basta` e il programma con `e bona`.
- `conta i da 1 a n` include entrambi gli estremi e scende se `n < 1`. Se zero significa nessun giro, proteggi il ciclo con `bada se n > 0`. Il contatore è di sola lettura.

## Verifica

Usa il compilatore del progetto se disponibile. Controlla il file con `buhaiolo --controlla nome.buh`. Per provare il programma usa `buhaiolo --alo nome.buh` e fornisci le righe attese da `senti`. Per conservare un eseguibile usa `buhaiolo nome.buh -o nome`.

Per una singola espressione puoi usare `buhaiolo -e "maremma impestata 6 * 7"`. Con `-e` sono ammessi solo gli inizi `maremma impestata` e `boia de`.

Se il controllo passa ma la compilazione fallisce, separa gli errori di Clang e del linker dagli errori nel sorgente. Con `4` amici l'esempio stampa `A testa 4, da parte 1`. Con `0` verifica che il programma si fermi prima della divisione.
