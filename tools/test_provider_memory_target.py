#!/usr/bin/env python3
"""Compile actual provider TUs, prove SDK wrapper relocation; never flash."""
import json, pathlib, shlex, subprocess, os
root=pathlib.Path(__file__).resolve().parents[1]
out=pathlib.Path.home()/'.hermes/cache/scratch/provider-memory-target';out.mkdir(exist_ok=True)
commands=json.loads((root/'build/compile_commands.json').read_text())
entry=next(x for x in commands if x['file'].endswith('/NetworkApps.cpp'))
args=entry.get('arguments') or shlex.split(entry['command'])
compiler=pathlib.Path(args[0]);prefix=str(compiler).removesuffix('g++')
for name in ('NetworkApps','ProviderMemory','ProviderHttpExchange','ProviderHttpBody'):
    command=list(args)
    command[command.index(entry['file'])]=str(root/'firmware/src/boards/touch349/gadget'/(name+'.cpp'))
    command[command.index('-o')+1]=str(out/(name+'.o'))
    subprocess.run(command,cwd=entry['directory'],check=True)
lib=pathlib.Path.home()/'Library/Arduino15/packages/esp32/tools/esp32s3-libs/3.3.12/lib/libmbedcrypto.a'
obj=out/'platform.c.obj'
obj.write_bytes(subprocess.check_output([prefix+'ar','p',str(lib),'platform.c.obj']))
subprocess.run([prefix+'ld','-r','--wrap=esp_mbedtls_mem_calloc',str(obj),str(out/'ProviderMemory.o'),'-o',str(out/'wrapped.o')],check=True)
relocations=subprocess.check_output([prefix+'objdump','-r',str(out/'wrapped.o')],text=True)
assert '__wrap_esp_mbedtls_mem_calloc' in relocations
# mbedTLS's compiled allocator pointer is rewritten, not just our test probe.
section=relocations.split('RELOCATION RECORDS FOR [.data.mbedtls_calloc_func]:')[1].split('\n\n')[0]
assert '__wrap_esp_mbedtls_mem_calloc' in section,section
print(section)
mem=out/'esp_mem.c.obj'
mem.write_bytes(subprocess.check_output([prefix+'ar','p',str(lib),'esp_mem.c.obj']))
free_reloc=subprocess.check_output([prefix+'objdump','-r',str(mem)],text=True)
assert 'heap_caps_free' in free_reloc  # SDK free accepts both internal and PSRAM heaps.
print('SDK esp_mbedtls_mem_free delegates to heap_caps_free PASS')
print('Actual ESP32 provider TUs compiled; SDK mbedtls_calloc relocation targets wrapper PASS')
