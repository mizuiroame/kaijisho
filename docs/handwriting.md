# Writing kanji

`source/kd_hand.c` compares what's written with KanjiVG's 6,614 drawings of kana and kanji; nothing is learned, and
nothing written is kept. Two steps: where the ink goes in which direction, whatever the strokes, keeps 260 drawings;
then their strokes are matched one by one, in any order and direction (each costs a little), and also in order with up
to three joined. The commonest characters are preferred a little.

On a PC: 4.4 ms each on average, 17 to 23 ms the worst, and about 0.1 s once to read the drawings. Not measured on the
console.

## How well

`make -C tests hand` (an answer that is drawn alike counts: へ and ヘ, カ and 力, small and large kana).

**Tomoe** (`KIND=tomoe`): the 6,410 characters of Tomoe 0.6.0's `handwriting-ja.xml`, drawn by its authors, not from
KanjiVG; 380 of them with another number of strokes. LGPL 2.1; it's only read by this test: neither it nor anything made
from it is in the app or in this repository. The recognizer wasn't changed after seeing these numbers, nor tuned before.

| Strokes | Characters | Top 1 | Top 5 |
|---|---|---|---|
| 1 | 16 | 75.0% | 87.5% |
| 2-3 | 124 | 86.3% | 94.4% |
| 4-5 | 262 | 95.0% | 98.9% |
| 6-8 | 948 | 97.4% | 99.7% |
| 9-12 | 2,166 | 97.5% | 99.7% |
| 13-16 | 1,766 | 97.6% | 99.9% |
| 17-20 | 816 | 98.4% | 99.9% |
| 21 or more | 312 | 100.0% | 100.0% |
| all | 6,410 | 97.4% | 99.6% |

Of its 54 kana: top 1 85.2%, top 5 88.9%. They are the weak side, as are kanji of two or three strokes.

**Synthetic** (`KIND=synthetic`, seed 1): 3,000 of KanjiVG's drawings turned, slanted, stretched, bent and shaken. They
are the templates' own shapes, so this is optimistic; it measures the tolerance to mistakes.

| Mistake | Top 1 | Top 5 |
|---|---|---|
| none | 96.4% | 99.0% |
| strokes in any order | 95.8% | 98.7% |
| three strokes of ten the other way | 96.0% | 99.1% |
| two strokes joined | 97.0% | 99.1% |
| a stroke missing | 85.8% | 95.7% |
| a stroke cut in two | 96.8% | 99.3% |

Neither is people's hurried writing on a screen: expect less with it. No freely licensed set of that was found.
