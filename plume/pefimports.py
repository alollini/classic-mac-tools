# Liste les bibliothèques et fonctions importées par un exécutable PEF (Mac OS 9).
import struct, sys
d = open(sys.argv[1], 'rb').read()
nsec = struct.unpack('>H', d[32:34])[0]
for i in range(nsec):
    h = d[40 + i*28: 40 + (i+1)*28]
    kind = h[24]; cont_off = struct.unpack('>I', h[20:24])[0]
    if kind == 4:
        L = d[cont_off:]
        nlibs, nsyms = struct.unpack('>II', L[24:32]); str_off = struct.unpack('>I', L[40:44])[0]
        base = 56 + nlibs*24; strs = L[str_off:]
        syms = [strs[(struct.unpack('>I', L[base+k*4:base+k*4+4])[0]) & 0xFFFFFF:].split(b'\0')[0].decode() for k in range(nsyms)]
        idx = 0
        for k in range(nlibs):
            lib = L[56+k*24:56+(k+1)*24]
            noff = struct.unpack('>I', lib[:4])[0]; nimp, first = struct.unpack('>II', lib[12:20])
            flags = lib[22]
            nm = L[str_off+noff:].split(b'\0')[0].decode('mac_roman')
            print('%-24s %3d fonctions%s' % (nm, nimp, ' (faible)' if flags & 0x40 else ''))
            if len(sys.argv) > 2: print('   ', ', '.join(syms[first:first+nimp]))
