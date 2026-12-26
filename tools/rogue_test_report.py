"""Named project checks. Run any tools/test_*.py directly or via Build.cmd."""
import os  # BUILD_WORKFLOW
import sys
from contextlib import contextmanager


def _result(status, color, label):
    # Build.cmd pipes the console through tee, so isatty() alone would
    # disable colors. Report counts separately from the human-readable text.
    fd = os.environ.get("ROGUE_TEST_FD")
    tag = f"[{status}]"
    if fd or sys.stdout.isatty():
        tag = f"\033[{color}m{tag}\033[0m"
    print(tag, label, flush=True)
    if fd:
        os.write(int(fd), (status + "\n").encode("ascii"))


def passed(*label):
    """Call only after every assertion in a named check has succeeded."""
    _result("PASS", 32, " ".join(map(str, label)))


def to_do(label):
    """An explicitly unimplemented test has no passing result."""
    _result("TO_DO", 33, label)


@contextmanager
def known_failing(label, expected):
    """Match one exact assertion message. Unexpected errors still fail the run."""
    if not expected:
        raise ValueError("Provide the expected assertion message")
    try:
        yield
    except AssertionError as error:
        if str(error) != expected:
            raise
        _result("KNOWN_FAILING", 33, label)
    else:
        # Match the C runner. A fixed issue needs its marker removed.
        raise AssertionError(f"KNOWN_FAILING_PASS - remove the marker for {label}")
