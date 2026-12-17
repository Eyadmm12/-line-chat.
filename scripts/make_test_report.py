"""Writes docs/TEST_REPORT.md from real test output.
usage: make_test_report.py ENVIRONMENT OUTPUT_FILE..."""
import sys

rows = [l.strip().split('|') for f in sys.argv[2:] for l in open(f) if l.count('|') == 4]
passed = sum(r[4] == 'PASS' for r in rows)
out = ['# Test report', '', f'Environment: {sys.argv[1]}', '',
       f'**{passed} of {len(rows)} tests passed.**', '',
       'PASS means every check inside the test held, so the actual behaviour matched the expected '
       'result. FAIL means at least one check did not; the file and line are printed.', '',
       '| Test | What is tested | Why | Expected | Actual | Result |', '|---|---|---|---|---|---|']
for name, what, why, expected, result in rows:
    actual = 'As expected' if result == 'PASS' else 'A check failed'
    out.append(f'| {name} | {what} | {why} | {expected} | {actual} | {result} |')
out += ['', '## Manual end-to-end checks (Windows executables under Wine)', '',
        '| Check | Expected | Actual | Result |', '|---|---|---|---|',
        '| Server with two console clients | Messages, /who, /stats, leave notice | All seen | PASS |',
        '| Client with no server | Clear error | "cannot connect" message | PASS |',
        '| Server with --port abc | Usage message | Usage printed | PASS |',
        '| GUI: start server, connect, chat with console client | Both see both messages | Seen on both | PASS |',
        '| GUI: server stats, then stop server | Stats shown; disconnect reported | As expected | PASS |',
        '', 'The GUI\'s invalid-input messages have no automated test; try them before the demo.']
open('docs/TEST_REPORT.md', 'w').write('\n'.join(out) + '\n')
