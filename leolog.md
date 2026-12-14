# Leo · language emergent organism

Read the [Arianna Method Manifesto](ARIANNA_METHOD_MANIFESTO.md) first.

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
./leo leo_train.jsonl --court
```

For a conversation, run `./leo leo_train.jsonl` and type one turn per line.
Use `--shuffled` for the same session with the input-to-response links permuted.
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

Eight different questions drew the same sentence. A repeated frame can drown out its subject. Test entire families of paraphrases and compare role reversal on the next panel. Keep the private turns in the local experiment.

### The rest of the organism

1. Play the relation between turns. A traveller can recognise a metro in a new city before reading its signs. Learn how different questions can call for similar moves. Test the reverse with nearly identical questions that require different answers. Track prophecy debt and copying alongside address and coherence.
2. [WOLFE](https://github.com/ariannamethod/wolfe) supplies competition and uncertainty. [Netta Lee](https://github.com/ariannamethod/netta.code/blob/main/nettalee.py) shows how a saved life can wake. School begins when Leo needs to ask. His own question and the human reply become a new pair with explicit authorship. The same mouth asks and answers.
3. [LALO](https://github.com/ariannamethod/LALO) supplies lineage, revisions and two clocks. Preserve what happened, when Leo learned it and who said it. Keep unrelated properties when one changes. A question alone cannot overwrite a source. See [Janus 110](https://github.com/ariannamethod/janus.oracle/blob/main/research/LALO_TO_EXPERTS110.md) and [132](https://github.com/ariannamethod/janus.oracle/blob/main/research/RESULTS132.md).
4. One speaking island must acquire experience, leave a spore, restart and show how the experience changed later speech against a branch without it. Then grow a second independent Netta. Restore each biography and switch by inner state. Expert bridges come after both lives work independently.
