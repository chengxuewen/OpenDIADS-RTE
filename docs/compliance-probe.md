# Compliance probe — what cppcheck 1.90 and gcov can and cannot prove

> Status: feasibility record (R-11, P0-5). This page records a **negative** result where
> it is negative; it is evidence, not a compliance gate. The licensing question for a
> commercial MISRA/GJB toolchain is handed to the P2-opening adjudication (D52).

## 1. cppcheck

| Item | Observed |
|---|---|
| Installed | No (`which cppcheck` empty; apt reports `1.90-4build1` as the only candidate) |
| MISRA C:2004 rule set | **Not implemented** by 1.90 — the `misra` addon arrives in later releases and even then only covers a subset |
| Conclusion | cppcheck on this host **cannot** produce a MISRA verdict. Installing it would add a style/bug linter, not a compliance tool. Recorded as negative. |

## 2. gcov

| Item | Observed |
|---|---|
| Tool | `gcov (Ubuntu 9.4.0)` present and working |
| Method | `gcc --coverage` on `src/vm.c`, run `tests/test_load_rules.c`, then `gcov` |
| Result | Line coverage produced (`File 'src/vm.c'; Lines executed: 31.87% of 182`) |
| What that number means | The load-rule harness exercises the **loader** only. The dispatch bodies are covered by the golden runs (ctest), not by this probe. The 31.87% is a probe artifact of running one harness, not the project's coverage. |
| Coverage kind | **Statement/line only.** gcov gives no MC/DC, no branch-pair coverage, no requirement traceability. |
| Conclusion | gcov proves which lines ran; it cannot prove the code is correct, nor that every condition was evaluated both ways (MC/DC), which is what DO-178C / GJB 5369 assurance levels ultimately ask for. |

## 3. What neither tool proves

- No MISRA C:2004 rule conformance (cppcheck 1.90 has no rule set).
- No MC/DC or decision coverage (gcov is line/branch, not condition-pair).
- No static proof of the six load MUSTs — those are proven by `tests/test_load_rules.c`
  (one assertion per rule) and the `gneg_checksum` golden, which is stronger evidence
  than a linter verdict for this specific contract.
- No proof of the "no file-scope mutable state" invariant (T-2). That is checked by
  reading: every function takes `odi_vm_ctx *`, and `grep -nE '^static [^(]*;' src/*.c`
  must be empty.

```bash
# The T-2 invariant, executable.
grep -nE '^static[^(]*;' src/*.c    # must print nothing
```

## 4. Handed forward

A commercial MISRA C:2004 / GJB 5369 checker (or an LDRA/Polyspace class tool) is the
only path to a real compliance gate. That purchase/licensing decision is **not** made
here — it belongs to the P2-opening adjudication (D52), where the compliance tier is
priced against the delivery line.

The light probe above is enough to say: the code is strict-C89 clean, the load contract
is test-proven, and a compliance claim would need a tool we do not have.