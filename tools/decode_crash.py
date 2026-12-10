#!/usr/bin/env python3
"""Decode a downloaded crash with the exact archived firmware.elf; never contacts a device."""
import argparse,hashlib,json,os,shutil,subprocess
from pathlib import Path

def decode(report, elf, addr2line=None):
 if report.get('format')!='flightwall-crash-v1':raise ValueError('Unsupported crash report format')
 if not report.get('available'):return 'No recorded crash.'
 if not report.get('registers_valid') or not report.get('backtrace'):return 'Reset-only or partial report: no backtrace available.'
 expected=report.get('elf_sha256','')
 actual=hashlib.sha256(Path(elf).read_bytes()).hexdigest()
 if len(expected)!=64 or actual!=expected:raise ValueError('ELF SHA-256 mismatch; use the exact ELF from the failing firmware build')
 addresses=[int(frame['pc'],16) for frame in report['backtrace']]
 if not 1<=len(addresses)<=16 or any(not 0<=pc<=0xffffffff for pc in addresses):raise ValueError('Invalid backtrace')
 executable=addr2line or shutil.which('xtensa-esp32s3-elf-addr2line') or str(Path(os.environ.get('PLATFORMIO_CORE_DIR',str(Path.home()/'.platformio')))/'packages/toolchain-xtensa-esp32s3/bin/xtensa-esp32s3-elf-addr2line')
 return subprocess.check_output([executable,'-a','-f','-C','-i','-p','-e',str(elf)]+[hex(pc) for pc in addresses],text=True)

def main():
 parser=argparse.ArgumentParser(description=__doc__)
 parser.add_argument('report',type=Path);parser.add_argument('--elf',type=Path,required=True);parser.add_argument('--addr2line')
 args=parser.parse_args()
 try:print(decode(json.loads(args.report.read_text()),args.elf,args.addr2line))
 except (ValueError,TypeError,OSError,KeyError,subprocess.CalledProcessError) as error:parser.exit(1,str(error)+'\n')
if __name__=='__main__':main()
