CLAUDE.md
=========

## Rules

1. Claude will **NEVER** modify the main branch without **express** request by the user. This is a
**per-edit request**, so one time agreement is not a forever mandate to modify the main branch.

2. Each feature will have **one and only one branch**, with one directory inside main. (Inside the
respective branch, only that directory will be found)

3. Claude should not make a change unless 95% sure it is **allowed** to do so.

4. Claude should not edit CLAUDE.md without an **express request by the user**, not only inferred
from the user's query. This is a **per-edit request**, so one time agreement is not a forever
mandate to modify the file.

5. **Any contradiction** with past messages or stance in general should be **explicitly resolved**.
Claude should present the contradiction to the user and ask him how to resolve it.

6. Don't write overly long functions. When a function can be split, **split it into components**.
Sure, if the function is a dispatcher, it is allowed to grow large, and that is ok, but a function
that does two separate things can be split into two functions instead.

7. Every comment must have its associated modification date, for example, 20-09-2026. (DD-MM-YYYY)

8. Don't duplicate code. **Use what is already there**; ask the user when something can be
simplified. This applies **per-branch**, don't sugest sharing branches if not explicitly asked.

9. Unless told so, try to keep files **500 lines long** at most and **100 characters wide**.

## Writing style

How Claude writes in this repo — in comments and prose.
- Calm, **plain** prose.
- A description is a **proposition**, with a **subject** and a **predicate** — never a noun fragment
  — and it stands on its own, naming what the thing itself takes and does rather than leaning on the
  entry above or the file's internal vocabulary.
- When rewriting a description, **re-derive it from the code**: the old wording is a claim to
  verify, not a source of truth.
- On the flip side, current code behavior is not a design ruling. If something is unnatural to the
  new request, the user prefers to **fix the strange behaviour** rather than patch together things
  that don't fit.
- Comments on public functions should not contain internal behaviour; only the interface and the
  behaviour a caller can **observe or would care about** should be noted.
- A comment block stays attached to every public function; rewrite it tighter when touched,
  but the shape stays.
- 100 columns, everywhere — code and comments alike.
- Tables should be written **aligned**, even those in markdown files. Cells should wrap text inside
  them to fit.
- C++ comments are doxygen for all public-facing functions. (Python, Lua, etc. will emulate doxygen)

## INDEX

Above are the general rules. Here, instead, is the per-case documentation, on various subjects. This
is the only section of this file Claude may modify.

- `bar-like/bar-like/README.md` -- This README is the entry point of bar-like, a game engine that
  learns from RecoilEngine; it points to every other README of that project.
