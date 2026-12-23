#!/usr/bin/env python3
"""Install the Mitsuba wheel whose type stubs match this checkout.

Read the Docs runs this script before Sphinx, which renders the API reference
from the stubs in the wheel. Development versions are not available on PyPI
and use the newest release instead.
"""

import re
import subprocess
import sys
from pathlib import Path

header = Path(__file__).resolve().parents[1] / 'include/mitsuba/mitsuba.h'
defs = dict(re.findall(r'#define\s+MI_VERSION_(\w+)\s+"?([^"\s]*)"?',
                       header.read_text()))
version = '.'.join(defs[k] for k in ('MAJOR', 'MINOR', 'PATCH'))
spec = 'mitsuba' if defs['DEV'] else f'mitsuba=={version}'

subprocess.check_call([sys.executable, '-m', 'pip', 'install', '--no-deps',
                       '--only-binary', ':all:', spec])
