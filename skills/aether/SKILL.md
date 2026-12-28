---
name: aether
description: Write, check, run and fix programs in Aether, the small statically typed language with .aether files and the `aether` command. Use it when asked for Aether code, when a project has .aether files, or when the Aether compiler prints a diagnostic such as [SYN-001] or [FX-001].
---

# Writing Aether

You have probably seen little or no Aether. What comes to mind while you write it is another
language, so read the card first and let the compiler correct you.

## Before the first program

Read `references/card.md`, all of it (about 2,000 tokens). It holds the program shape, control
flow, functions, records, arrays, text and the common diagnostics. The card and the guides say to
emit raw source only: that is for an answer in a chat. Here, write files.

| File | What it is | How to use it |
|---|---|---|
| `references/card.md` | the core of the language | read it whole, once |
| `references/guide.md` | the working guide, about 15,000 tokens: maps, JSON, `par`, modules, contracts, files, HTTP | read the section you need |
| `references/full_guide.md` | everything, with a list of every builtin at the end | search it, do not read it whole |

In a clone of the repository these are `docs/aether_card.md`,
`docs/aether_for_llms_medium_contexts.md` and `docs/aether_for_llms_and_others.md`.

## Check, then run

```sh
aether --no-run prog.aether
aether --deny net,proc,ext,sys --max-steps 1000000000 prog.aether
```

The first line only compiles: a correct program prints nothing and exits 0. The second runs it with
no network, tasks, native plugins or hardware queries; drop a class from the list when the program
needs it. `--max-steps` stops a program that never ends and names the line it was at; a billion steps
take about ten seconds. It does not count time spent waiting for input. Exit status 1 is a compile
error, a run-time error, a broken contract or that limit.

1. Write the smallest version that does something, and check it. Then add to it, and check after
   each function rather than once at the end.
2. Read every diagnostic. Each has a code, a line and usually a `hint:` with the form to write. Use
   the hint as it is written. A syntax error hides the errors after it, so expect a few rounds.
3. If the same code comes back after a fix, stop guessing and search the guide for the code:
   `grep -n 'TYPE-001' references/full_guide.md`.
4. Treat a `warning:` as a mistake until you know why it is there.
5. Run the program on input whose answer you know. A program that compiles can still be wrong.

For a script, `--diagnostics-json` prints errors and warnings as a JSON array on standard error,
and nothing at all when there are none.

## Never invent a builtin

Before you call one that is not on the card, search for it:

```sh
grep -n 'read_lines' references/full_guide.md
```

A name that is nowhere in that file does not exist, and the compiler will say so (SCOPE-001). Write
a small function instead. There are no lambdas, no `map` or `filter`, no exceptions, no `match`, no
enums, no `i++` and no `for (...; ...; ...)`.

## What compiles and still surprises

```aether
type Point { x: Int = 0; }

fn setFirst(xs: Int[]) -> Void {
    xs[0] = 9;
    ret;
}

fn main() -> Void {
    let half: Int = 7 / 2;
    let a: Int[] = [1, 2];
    let b: Int[] = a;
    b[1] = 5;
    setFirst(a);
    let p: Point = new Point();
    let q: Point = p;
    q.x = 4;
    fx {
        println("n", 1, 2);
        println(7 / 2, " ", half, " ", 7 div 2, " ", -7 div 2);
        println(a[0], " ", a[1]);
        println(p.x);
        println(parse_int("12x"), " ", parse_int("x"));
        println(3.0, " ", round(2.5));
    }
    ret;
}
```

```text
n12
3.5 3 3 -3
9 2
4
12 0
3.0 3
```

- `println` puts nothing between its arguments. Write the spaces.
- Braces in a text are only braces: `"total {a + b}"` prints them. The compiler warns about most of
  these in a `println` (FMT-001), and not in a text kept in a variable. Pass each value as its own
  argument.
- `/` gives a `Real`; an `Int` variable drops the fraction. `div` is integer division and rounds
  toward zero.
- `let b: Int[] = a;` copies an array, but a function that writes to an array parameter changes the
  caller's array. Records are shared both ways.
- `parse_int` reads the digits at the start and gives 0 when there are none. To check the input, use
  `let (n, ok) = try_parse_int(t);`.
- A `Real` keeps its `.0`. Use `format_float(r, 2)` for a fixed number of decimals.

## Is this copy current?

`VERSION`, beside this file, names the language version this copy came with, and `aether --version`
prints the installed one. If they differ, copy the folder again from
`share/aether/skills/aether` in the directory Aether is installed under. Example programs are in
`share/aether/examples` there.
