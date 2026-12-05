"""Validate owner-provided content, never manufacture or authenticate hardware evidence."""
import argparse
from pathlib import Path

EXPECTED = (
    'READY uno-allocation-lab version=1 baud=9600', 'OK RESET',
    'RESULT id=1 elevator=A etd_a=7.0 etd_b=8.0', 'OK QUEUE elevator=A floor=4',
    'STATE a_floor=0 a_speed=2 a_queue=4 b_floor=10 b_speed=1 b_queue=none',
    'RESULT id=2 elevator=B etd_a=9.0 etd_b=8.0', 'OK RESET',
    'RESULT id=3 elevator=A etd_a=7.0 etd_b=8.0', 'ERROR code=RANGE',
    'STATE a_floor=0 a_speed=2 a_queue=none b_floor=10 b_speed=1 b_queue=none',
    'RESULT id=5 elevator=A etd_a=10.0 etd_b=10.0',
    'OK QUEUE elevator=A floor=0', 'OK QUEUE elevator=A floor=10',
    'STATE a_floor=0 a_speed=2 a_queue=10 b_floor=10 b_speed=1 b_queue=none',
    'OK CLEAR elevator=A',
    'STATE a_floor=0 a_speed=2 a_queue=none b_floor=10 b_speed=1 b_queue=none',
)

def validate(text):
    """No filtering of failures/resets/extra output; allow only platform line endings."""
    lines = text.splitlines()
    if tuple(lines) != EXPECTED:
        for i in range(max(len(lines), len(EXPECTED))):
            actual = lines[i] if i < len(lines) else '<missing>'
            expected = EXPECTED[i] if i < len(EXPECTED) else '<end>'
            if actual != expected:
                return False, f'Line {i+1}: expected {expected!r}; received {actual!r}'
    return True, 'Content matches; hardware origin still requires owner evidence and test conditions.'

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', type=Path)
    parser.add_argument('--origin', required=True, choices=['owner-serial-monitor'])
    args = parser.parse_args()
    try:
        ok, detail = validate(args.capture.read_text(encoding='utf-8-sig'))
    except (OSError, UnicodeError) as error:
        print(f'FAIL unreadable capture: {error}'); return 2
    print(('PASS ' if ok else 'FAIL ') + detail)
    return 0 if ok else 1

if __name__ == '__main__':
    raise SystemExit(main())
