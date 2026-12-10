#!/usr/bin/env python3
"""Verify report validation, exact-ELF guard and argument-safe symbolization."""
import hashlib,tempfile
from pathlib import Path
from unittest.mock import patch
from decode_crash import decode
with tempfile.TemporaryDirectory() as folder:
 elf=Path(folder)/'firmware with spaces.elf';elf.write_bytes(b'exact ELF fixture')
 report=dict(format='flightwall-crash-v1',available=True,registers_valid=True,elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),backtrace=[dict(pc='0x42001000',sp='0x3fc90000')])
 with patch('decode_crash.subprocess.check_output',return_value='FlightWall::function at main.cpp:123\n') as run:
  assert 'FlightWall::function' in decode(report,elf,'/tool path/addr2line')
  args=run.call_args[0][0];assert args[0]=='/tool path/addr2line' and args[-1]=='0x42001000' and str(elf) in args
  run.reset_mock()
  for bad in [dict(report,elf_sha256='0'*64),dict(report,format='wrong'),dict(report,backtrace=[dict(pc='-1')]),dict(report,backtrace=report['backtrace']*17)]:
   try:decode(bad,elf);raise AssertionError('Invalid report accepted')
   except ValueError:pass
  assert not run.called
  assert decode(dict(report,available=False),elf)=='No recorded crash.'
  assert 'no backtrace' in decode(dict(report,registers_valid=False),elf)
print('Crash decoder: exact ELF SHA-256, format/depth/address validation, partial/empty reports and safe subprocess arguments passed')
