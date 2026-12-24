import subprocess as sp,pathlib as p,concurrent.futures as cf,sys,os
P=p.Path
work=P('work').resolve()
os.chdir('outputs/ESPFlash')
sdk=(work/'MacOSX14.5.sdk').as_posix()
bin=next(work.glob('llvm-mingw-*'))/'bin'
defs=next(s for s in (work/'build/build.ninja').read_text().splitlines() if s.startswith('  DEFINES = ') and 'SERIAL_FLASHER' in s)
flags=['-Os','-DNDEBUG','-isysroot',sdk,'-Ivendor/flasher/include','-Ivendor/flasher/private_include','-Isrc','-Iport','-Imac']+[x for x in defs.split() if x.startswith('-DSERIAL_')]
def build(arch):
 d=work/arch
 d.mkdir(exist_ok=True)
 def compile(f):
  o=d/('_'.join(f.parts[-2:])+'.o')
  if o.exists() and o.stat().st_mtime>f.stat().st_mtime and (f.suffix=='.c' or 'all' not in sys.argv):return o
  args=['-std=c17'] if f.suffix=='.c' else ['-std=c++20']
  if f.suffix=='.mm':args+=['-fobjc-arc','-fblocks']
  sp.run([bin/'clang-20.exe','-target',arch+'-apple-macos12',*flags,*args,'-c',f.as_posix(),'-o',o],check=True)
  return o
 sources=list(P('vendor/flasher/src').rglob('*.c'))+[P('src/backend.cpp'),P('port/mac_port.mm')]
 if P('mac/main.mm').exists():sources.append(P('mac/main.mm'))
 with cf.ThreadPoolExecutor(4) as pool:objs=list(pool.map(compile,sources))
 if len(sources)<47:return
 sp.run([bin/'ld.lld.exe','-flavor','darwin','-arch',arch,'-platform_version','macos','12.0','14.5','-syslibroot',sdk,'-dead_strip','-o',d/'ESPFlash',*objs,'-framework','UniformTypeIdentifiers','-framework','AppKit','-framework','Foundation','-framework','IOKit','-framework','CoreFoundation','-lSystem','-lc++','-lobjc'],check=True)
with cf.ThreadPoolExecutor(2) as ex:list(ex.map(build,['x86_64','arm64']))


