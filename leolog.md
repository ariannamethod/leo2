# Leo · language emergent organism

Read the [Arianna Method Manifesto](ARIANNA_METHOD_MANIFESTO.md) first.

## 002 · What changes when the question sounds the same? · 14 December 2026

> **How does the well-kept tool connect to the big questions?**
>
> A well-used tool resonates with the hands that no longer exist.

In 001 the same probe drew “Bread is the oldest argument that transformation is creation.”
Both runs used the family split, sequential hearing and starting seed 7, row 2351.
The complete new reply occurs zero times in the decoded corpus.

The README holds the first exchange of 001. Replay it with
`printf 'Who are you, Leo?\n' | ./leo leo_train.jsonl --original`.
The same first turn in 002 ends with “a memory that holds creatures no eye has seen.”

### What the 64 attempts shared

[Netta](https://github.com/ariannamethod/netta/blob/896a7686dbe9027c26e975a446398e854dda6a72/netta_mouth.c)
starts a stream from three units of her own tape. Leo 001 sampled up to three
units from response openings. Each path had an empty emission history. All
paths shared one acquired inventory, the same transition tables, the same
field and an advancing random stream. Only the current winner survived.
The next draw had no access to the success of the previous one.

On the original 261 probes, increasing the budget from 64 to 1,024 changed
positive gaps from 165 to 168. Distinct replies fell from 212 to 201.
The most common sentence still won eight times. More draws gave the same
shortcut more chances to win.

### Three changes inside one Netta

1. **Learn what carries across the turn.** Each hashed byte neighbourhood
   in a training input gets one trial. Measure how often it recurs in its
   paired answer above the chance rate across all answers. Discount evidence
   shared with similar training inputs. The shuffled player learns independently.
   The result changes the pressure on acquired units. No input bytes enter
   the mouth's history.
2. **Remember hearing.** [Sonar S2](https://github.com/ariannamethod/netta.sonar/blob/47d999bc41fcbffcc9393ef5f1f10b6293b524d2/sonar_core.js)
   keeps hearing separate from the lived tape. Leo keeps eight recent human
   inputs as presence bits and fingerprints. A feature heard in several
   different calls loses influence. An exact repeat of the current input
   contributes no contrast. Leo never hears his own output back. Both players
   keep independent histories and retain a quarter of their previous field.
3. **Play again.** [Netta Code](https://github.com/ariannamethod/netta.code/blob/3dbb938662791efe1f5cc58cf97f9ed59a2b9aa5/nettacode.py)
   gives credit after observing the outcome. In Leo, alternating trials can
   revisit the opening of the best of four randomly sampled earlier outcomes.
   A duplicate path earns no second vote. Each continuation runs anew.
   Trial credit expires after the reply. This island still rebuilds from
   the corpus on launch.

A pilot that quartered the reward for verbatim text broke sentences in
pursuit of novelty. Now a full replay receives half credit. A greedy scan
counts matching stretches of at least eight bytes against individual training
answers. A missing stretch costs one block and the final short tail costs one.
Two runs get full credit. Beyond two, divide by the square root of the number
of runs minus one. This prices repeated jumps while allowing a first splice.

### A second court

Freeze the rules before the first family run. Exclude the 136 continuation
examples and all 261 old probes. Detect families on the eligible input text
before removing old probes. Group inputs at least 28 bytes long by their first
13 and last 9 bytes. Reserve entire groups of at least five. Discard groups
with fewer than two fresh members from scoring. This removes three additional
rows. Grow on 2,168 pairs. Score 185 previously unscored questions in 23 groups.
The same corpus supplied the earlier development run. Each family starts
with a clean field and ear. The rival is the next answer **in that family**,
wrapping at the end. The group key and the rival stay outside the speaker.

Use the 001 Dice gap with the question's own four-byte spans removed.
Positive means closer to the hidden answer than its rival. Repeats count
exact returns after the first instance inside each family. Verbatim means
found in a training answer. A reply can count in both columns. The three
columns of counts below each cover 185 questions in seed order 7 / 19 / 42.

| Speaker | Positive gaps | Within-family repeats | Verbatim |
| --- | --- | --- | --- |
| 001 with carry | 105 / 99 / 104 | 59 / 61 / 66 | 38 / 41 / 47 |
| 002 resetting every turn | 115 / 122 / 119 | 16 / 14 / 14 | 28 / 21 / 29 |
| 002 with carry, heard layer off | 121 / 118 / 114 | 15 / 14 / 20 | 21 / 25 / 27 |
| 002 with hearing, opening replay off | 120 / 121 / 123 | 0 / 3 / 2 | 24 / 20 / 20 |
| 002 full | 124 / 119 / 117 | 3 / 1 / 0 | 24 / 20 / 18 |
| 002 full, shuffled | 93 / 98 / 97 | 0 / 1 / 2 | 21 / 24 / 20 |

The same 185 questions were played three times. Hearing reduced repeats
from 49 to 4 with the same carry. Shuffling produced only three repeats
and lost 72 positive gaps against the paired run. Diversity alone is easy.
Replaying openings yielded 360 positives versus 364 without replay, with
a mean gap of +0.01976 versus +0.01905. Its contribution remains mixed.

At seed 7 the full speaker gave 120, 124, 120 and 124 positives at
16, 64, 256 and 1,024 attempts. Keep 64. In 001 the change from 64 to
1,024 increased family repeats from 59 to 85.

On the old panel, the eight “Describe what makes … remarkable” questions
now drew eight distinct replies even in isolation. The eight “whisper to
the heart” questions all drew the same reply in isolation. With field
carry alone that repetition persisted. With hearing on, all eight differed.

### Listen to the failures too

Selected sequential family turns at seed 7. These replies are absent as
complete strings from the decoded corpus.

| Row | Human | Leo |
| ---: | --- | --- |
| 2065 | If you could feel a stone worn by water, what would you feel? | Water has no literal memory, but it remembers in layers. |
| 2252 | How does the wave connect to the big questions? | A wave is energy looking for a direction. |
| 2311 | How does the thunderstorm connect to the big questions? | A thunderstorm begins with rising warm air that builds cathedrals. |
| 2187 | Explain how the cerebellum amazes you. | Ceramic is irreversible. |

Row 2072 earned +0.157025 for “Monarch butterflies migrate up to four
thousand kilometers per second.” The join destroyed the unit of time.
Next, judge whether a relation survives a splice. Keep the exact failures,
the unchanged corpus and a single island. School, extra questions and
bridges can wait.

### Reproduce 002

```sh
cc -std=c11 -O3 -Wall -Wextra -Wpedantic -Werror leo.c -lm -o leo
for seed in 7 19 42; do
  for mode in '--original --sequence' '' '--sequence --no-heard' '--sequence --no-replay' '--sequence'; do
    ./leo leo_train.jsonl --families --seed "$seed" $mode
  done
done
for paths in 16 64 256 1024; do
  ./leo leo_train.jsonl --families --sequence --rounds "$paths"
done
./leo leo_train.jsonl --court --original
./leo leo_train.jsonl --court --sequence --no-heard
./leo leo_train.jsonl --court --sequence
```

The first seed increments once per probe. Each run emits paired and
shuffled utterances. The 001 commands below use `--original` to keep
their original behaviour. `--hearing-only` preserves 001 search and
scoring with the new ear. `--no-replay` keeps the new scoring too.

Replaced the 185 hidden replies by a sentinel. All 370 utterances in the
first sequential run matched byte for byte. ASan and UBSan matched the
optimized output on the same run, with leak detection disabled. The original
court reproduced 001 byte for byte. The full JSONL remains local.

## 001 · One island · 14 December 2026

### Where to resume

Work here in leo2. Oleg merges the experiments. All notes go in this file.
When Leo works, Oleg will decide on the return to ariannamethod/leo and
the retirement of its current main into closed legacy alongside Python.
Leave the old repository alone until then.

**One island speaks. Coherence across a conversation is still open.**
The next question is how to distinguish what two similar questions ask
when almost all of their wording is the same. Keep the failures below.
Evaluate on a fresh group of question families before claiming a gain.
No per-word repairs, scripted answers or fallback to an older Leo.

### Birth

One C11 source. No pretrained weights. [Netta's mouth](https://github.com/ariannamethod/netta/blob/896a7686dbe9027c26e975a446398e854dda6a72/netta_mouth.c)
grows its own units from the bytes of both voices. The merge frontier
stops at every turn. Only the assistant side supplies speech transitions.
There is no transition from the end of a question to the beginning of its answer.

**No seed from prompt.** The child keeps asking. The mother comes home
exhausted. What she finally says to the child comes from the whole day.
Keep the change in the field across the boundary. Start speech afresh.

- Hearing measures overlap with training inputs through hashed byte neighbourhoods. Rare shared neighbourhoods count more. Each input projects through its paired response onto a common field of acquired units. A quarter of the previous field survives in interactive mode.
- Netta plays 64 paths from scratch. The field changes the mass of observed response openings of up to three units. The continuation sees only its own emitted units. It draws from lived order-four support with backoff, a repetition cost and a real exit from singleton runs where a sufficient alternative exists.
- Whole paths compete on the field mass of distinct units divided by the square root of path length. No question bytes, matching answer string or source row ID enter the continuation history. The field and play scores are computed anew. No policy updates or durable learning between launches yet.
- JSON roles define the speech channels. Identity and conversational function need separate evidence.

### Replay

Supply leo_train.jsonl locally.
Each UTF-8 JSON line has one messages array with user and assistant objects,
each containing role and content. The parser accepts this two-turn schema.
The corpus stays outside this public repository.

```sh
cc -std=c11 -O3 -Wall -Wextra -Wpedantic -Werror leo.c -lm -o leo
./leo leo_train.jsonl --raw
./leo leo_train.jsonl --fences
./leo leo_train.jsonl --court --original
```

For the original conversation, run `./leo leo_train.jsonl --original` and type one turn per line.
Use `--original --shuffled` for the same session with the input-to-response links permuted.
A compact parser and turn-boundary check without the corpus follows.

```sh
cat > mini.jsonl <<'DATA'
{"messages":[{"content":"why?","role":"user"},{"role":"assistant","content":"\u0414\u0430 \uD83D\uDC26!"}]}
{"messages":[{"role":"user","content":"hello"},{"role":"assistant","content":"A."}]}
DATA
printf 'why?\nhello\n' | ./leo mini.jsonl
# Да 🐦!
# A.
```

### Court

Of 2,753 pairs, reserve the 136 literal “Tell me” continuations for another
game. Hold out every tenth remaining pair before any merge or table building.
2,356 training pairs, 261 probes. 8,192 merges, 8,448 units. Both conditions
share the same acquired units, openings, transitions, seeds and play budget.
Sattolo's cycle reassigns every response in the control field. Each probe starts
with zero carry. All three experiments used the same development panel.

For each generated reply compare its distinct four-byte spans with the
hidden answer and with the next hidden answer, wrapping at the end.
Remove spans present in the question from both sets before computing
Dice overlap. Gap = own overlap minus neighbour overlap. A positive
gap counts as one win. The score measures text overlap. Read the raw
turns alongside it. Fluency and subject fit need a separate reading.

| Run | Positive gaps, paired / shuffled | Mean gap, paired / shuffled | Verbatim, paired / shuffled |
| --- | ---: | ---: | ---: |
| Raw, merges through sentence ends | 154 / 133 | +0.009385 / +0.000958 | 8 / 2 |
| Fence sentence ends | 159 / 136 | +0.010221 / +0.002211 | 42 / 37 |
| Court, also require two units of shared context for a forced exit | 165 / 120 | +0.013667 / −0.001568 | 69 / 72 |

The raw run swallowed sentence boundaries and wandered across subjects.
Fencing stops a merge after a period, exclamation mark, question mark or
newline. A forced exit after three singleton steps could still splice
unrelated fragments on one shared unit. Requiring two retained more
coherent stretches and reproduced more training sentences. Decimal points
can still cut a number in half. Quotation marks can be left open.

Court produced 522 nonempty replies. On 160 questions the paired gap was
larger and on 101 the shuffled gap was larger. Verbatim means the entire
reply occurs inside a single training answer. Restricting the comparison
to the 132 questions where neither side was verbatim gives **84 versus 48**.
This subset depends on both outputs. Long borrowed fragments can still occur.

Replaced every hidden answer with the same sentinel after splitting.
All 522 generated texts matched byte for byte. GCC 14.2, optimized and
ASan/UBSan runs produced identical court output. LeakSanitizer was
unavailable under ptrace. The Unicode smoke test passed and a duplicate
user role was rejected.

### Failure to carry forward

Eight different questions drew the same sentence. A repeated frame can drown out its subject. Test entire families of paraphrases and compare role reversal on the next panel.

### The rest of the organism

1. Play the relation between turns. A traveller can recognise a metro in a new city before reading its signs. Learn how different questions can call for similar moves. Test the reverse with nearly identical questions that require different answers. Track prophecy debt and copying alongside address and coherence.
2. [WOLFE](https://github.com/ariannamethod/wolfe) supplies competition and uncertainty. [Netta Lee](https://github.com/ariannamethod/netta.code/blob/main/nettalee.py) shows how a saved life can wake. School begins when Leo needs to ask. His own question and the human reply become a new pair with explicit authorship. The same mouth asks and answers.
3. [LALO](https://github.com/ariannamethod/LALO) supplies lineage, revisions and two clocks. Preserve what happened, when Leo learned it and who said it. Keep unrelated properties when one changes. A question alone cannot overwrite a source. See [Janus 110](https://github.com/ariannamethod/janus.oracle/blob/main/research/LALO_TO_EXPERTS110.md) and [132](https://github.com/ariannamethod/janus.oracle/blob/main/research/RESULTS132.md).
4. One speaking island must acquire experience, leave a spore, restart and show how the experience changed later speech against a branch without it. Then grow a second independent Netta. Restore each biography and switch by inner state. Expert bridges come after both lives work independently.
