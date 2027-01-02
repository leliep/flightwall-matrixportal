#!/usr/bin/env python3
"""Keep production depth/version separate from the opt-in large-matrix experiment."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1];s=(root/'src/main.cpp').read_text()
a=s.index('#if !defined(FLIGHTWALL_FOUR_BITPLANE_TEST)');b=s.index('#if FLIGHTWALL_HAS_MATRIX\nconstexpr char DEVICE_NAME',a);block=s[a:b]
with tempfile.TemporaryDirectory()as d:
 p=Path(d)
 for matrix,height,test,timing,fast,prepare,guard16,guard15,guard14,guard13 in [(0,32,False,False,False,False,False,False,False,False),(1,32,False,False,False,False,False,False,False,False),(1,64,False,False,False,False,False,False,False,False),(1,64,True,False,False,False,False,False,False,False),(1,64,True,True,False,False,False,False,False,False),(1,64,True,True,True,False,False,False,False,False),(1,64,True,True,True,True,False,False,False,False),(1,64,True,True,True,True,True,False,False,False),(1,64,True,True,True,True,False,True,False,False),(1,64,True,True,True,True,False,False,True,False),(1,64,True,True,True,True,False,False,False,True),(0,32,True,False,False,False,False,False,False,False),(1,32,True,False,False,False,False,False,False,False)]:
  invalid=test and (not matrix or height!=64)
  text='#include <cstdint>\n#include <cassert>\n#include <cstring>\n'+block+'\nint main(){assert(BIT_DEPTH=='+str(4 if test or matrix else 3)+');assert(!strcmp(APP_VERSION,"3.6.1-dual-target.148'+('-b4-dmaprep13'if guard13 else '-b4-dmaprep14'if guard14 else '-b4-dmaprep15'if guard15 else '-b4-dmaprep16'if guard16 else '-b4-dmaprep1'if prepare else '-b4-timerfast1'if fast else '-b4-timing1'if timing else '-b4-test'if test else '')+'"));}\n'
  if not test:text=text.replace('3.6.1-dual-target.148','3.6.1.152')
  (p/'test.cpp').write_text(text)
  args=['c++','-std=c++11',f'-DFLIGHTWALL_HAS_MATRIX={matrix}',f'-DFLIGHTWALL_MATRIX_HEIGHT={height}']+(['-DFLIGHTWALL_FOUR_BITPLANE_TEST=1']if test else [])+(['-DFLIGHTWALL_TIMING_DIAG=1']if timing else [])+(['-DFLIGHTWALL_S3_FAST_TIMER=1']if fast else [])+(['-DFLIGHTWALL_S3_PREPARE_BEFORE_TIMER=1']if prepare else [])+(['-DFLIGHTWALL_S3_TIMER_16US=1']if guard16 else [])+(['-DFLIGHTWALL_S3_TIMER_15US=1']if guard15 else [])+(['-DFLIGHTWALL_S3_TIMER_14US=1']if guard14 else [])+(['-DFLIGHTWALL_S3_TIMER_13US=1']if guard13 else [])+[str(p/'test.cpp'),'-o',str(p/'test')]
  r=subprocess.run(args,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
  if invalid:assert r.returncode!=0 and 'Four-bitplane experiment is only'in r.stdout
  else:assert r.returncode==0,r.stdout;subprocess.run([str(p/'test')],check=True)
# Small display remains opt-in: the exact same 13-us variant must compile
# only with the explicit small-geometry flag; production remains untouched.
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'small.cpp').write_text('#include <cstdint>\n#include <cassert>\n#include <cstring>\n'+block+'\nint main(){assert(BIT_DEPTH==4);assert(!strcmp(APP_VERSION,"3.6.1-dual-target.148-b4-dmaprep13"));}\n')
 args=['c++','-std=c++11','-DFLIGHTWALL_HAS_MATRIX=1','-DFLIGHTWALL_MATRIX_HEIGHT=32','-DFLIGHTWALL_SMALL_MATRIX_TIMING_TEST=1','-DFLIGHTWALL_FOUR_BITPLANE_TEST=1','-DFLIGHTWALL_TIMING_DIAG=1','-DFLIGHTWALL_S3_FAST_TIMER=1','-DFLIGHTWALL_S3_PREPARE_BEFORE_TIMER=1','-DFLIGHTWALL_S3_TIMER_13US=1',str(p/'small.cpp'),'-o',str(p/'small')]
 subprocess.run(args,check=True);subprocess.run([str(p/'small')],check=True)
print('Production 3.6.1.152 uses four matrix bitplanes; archived explicit experiments retain their versions')

# Release tags use the first, canonical production declaration, not a test suffix.
import re
versions=re.findall(r'constexpr char APP_VERSION\[\] = "([^"]*)";',block)
assert versions[0]=='3.6.1.152'
workflow=(root/'.github/workflows/build.yml').read_text()
assert 'src/main.cpp | head -n 1)'in workflow

# The service identity and real release-tag gate must accept the production name.
import os,textwrap
route=(root/'src/RouteClient.cpp').read_text()
declaration=re.search(r'constexpr char routeUserAgent\[\] =\s*(.*?);',route,re.S)[1]
user_agent=''.join(re.findall(r'"([^"\n]*)"',declaration))
assert user_agent=='FlightWall-MatrixPortal/'+versions[0]+' (+https://github.com/leliep/flightwall-matrixportal/issues)'
assert re.fullmatch(r'\d+\.\d+\.\d+\.\d+',versions[0])
validation=re.search(r'- name: Validate release tag.*?run: \|\n(.*?)(?=      - name:)',workflow,re.S)[1]
validation='set -e\n'+textwrap.dedent(validation)
with tempfile.TemporaryDirectory() as d:
 env=dict(os.environ,GITHUB_ENV=str(Path(d)/'env'),GITHUB_REF_NAME='v'+versions[0])
 subprocess.run(['bash','-c',validation],cwd=root,env=env,check=True)
 assert (Path(d)/'env').read_text().strip()=='VERSION='+versions[0]
 env['GITHUB_REF_NAME']='v3.6.1-dual-target.151'
 assert subprocess.run(['bash','-c',validation],cwd=root,env=env).returncode!=0
for filename in ['README.md','GETTING_STARTED.md','PLATFORMIO.md']:
 assert versions[0] in (root/filename).read_text()[:350],filename
print('Version 3.6.1.152: service identity, real release tag validation and current documentation agree')
