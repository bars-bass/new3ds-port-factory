"""Файл игры (PE32) как плоская память гостя."""
import struct
class Image:
    def __init__(s, path):
        d = open(path, 'rb').read(); o = struct.unpack_from('<I', d, 60)[0]
        n, opt = struct.unpack_from('<H', d, o + 6)[0], struct.unpack_from('<H', d, o + 20)[0]
        s.entry_rva, s.base = struct.unpack_from('<I', d, o + 40)[0], struct.unpack_from('<I', d, o + 52)[0]
        s.size = struct.unpack_from('<I', d, o + 80)[0]; s.mem = bytearray(s.size); hs = struct.unpack_from('<I', d, o + 84)[0]
        s.mem[:hs] = d[:hs]; s.sections = {}; exec_secs = []
        for i in range(n):
            q = o + 24 + opt + 40 * i; nm = d[q:q + 8].rstrip(b'\0').decode(); vs, va, rs, ro = struct.unpack_from('<4I', d, q + 8)
            ch = struct.unpack_from('<I', d, q + 36)[0]
            s.mem[va:va + min(rs, vs)] = d[ro:ro + min(rs, vs)]; s.sections[nm] = (s.base + va, s.base + va + vs)
            if ch & 0x20000000: exec_secs.append((nm, s.base + va, s.base + va + vs))
        s.gap_code = [s.sections[k] for k in ('.text', '_rwcseg') if k in s.sections]
        s.code = list(s.gap_code); s.extra_entries = []
        entry = s.base + s.entry_rva
        for nm, lo, hi in exec_secs:
            if nm in ('.text', '_rwcseg', '.idr_dt', '.idr1_dt'): continue
            zpos = s.mem.find(b'\x00' * 12, max(lo, entry) - s.base, hi - s.base)
            chi = s.base + zpos if zpos != -1 else hi
            s.code.append((lo, chi))
            p = lo
            while p < entry and p + 4 <= chi:
                v = s.u32(p)
                if lo <= v < chi: s.extra_entries.append(v); p += 4
                else: break
        for src_s, dst_s, code_sz, rtbl, rcnt, ftbl, fcnt, xk, eps in (
            ('.idr', '.idr_dt', 0x10000, 0x6478b0, 0x649bd8, 0x647618, 0x649bd4, 0x6920,
             (0x1c7, 0x493, 0xb18, 0x1607, 0x1633, 0x1bf3, 0x1daf, 0x1e1e, 0x2619, 0x2de5, 0x8bd9)),
            ('.idr1', '.idr1_dt', 0x12000, 0x649ed0, 0x64c46c, 0x649c38, 0x64c468, 0xf91a,
             (0x210, 0x530, 0x1a80, 0x1ab0, 0x2210, 0x24f0, 0x2580, 0x2fb0, 0x39c0, 0x3bf0, 0xa71a)),
        ):
            if src_s in s.sections and dst_s in s.sections:
                slo, shi = s.sections[src_s]; dlo, dhi = s.sections[dst_s]; sz = min(shi - slo, dhi - dlo)
                if not any(s.mem[dlo - s.base:dlo - s.base + sz]):
                    s.mem[dlo - s.base:dlo - s.base + sz] = s.mem[slo - s.base:slo - s.base + sz]
                    for i in range(s.u32(rcnt)):
                        off = s.u32(rtbl + 4 * i) ^ xk; p = dlo - s.base + off
                        v = struct.unpack_from('<I', s.mem, p)[0]; struct.pack_into('<I', s.mem, p, (v + dlo) & 0xffffffff)
                    for i in range(s.u32(fcnt)):
                        off = s.u32(ftbl + 8 * i) ^ xk; val = s.u32(ftbl + 8 * i + 4)
                        struct.pack_into('<I', s.mem, dlo - s.base + off, val)
                    rng = (dlo, min(dhi, dlo + code_sz)); s.code.append(rng); s.gap_code.append(rng)
                    s.extra_entries.extend(dlo + ep for ep in eps)
        if '.idr_dt' in s.sections and bytes(s.mem[0x40c3a0 - s.base:0x40c3af - s.base]) == bytes.fromhex('5056ff15c020620050ff15c4206200'):
            s.mem[0x40c3a0 - s.base:0x40c3af - s.base] = b'\xb8' + struct.pack('<I', s.sections['.idr_dt'][0]) + b'\x90' * 10
        if '.idr1_dt' in s.sections and bytes(s.mem[0x40c87f - s.base:0x40c888 - s.base]) == bytes.fromhex('50e84bc51f0083c404'):
            s.mem[0x40c87f - s.base:0x40c888 - s.base] = b'\xb8' + struct.pack('<I', s.sections['.idr1_dt'][0]) + b'\x90' * 4
        s.imports = {}                                      # адрес ячейки IAT -> (dll, имя)
        p = struct.unpack_from('<I', d, o + 24 + 104)[0]
        while p:
            ilt, _, _, name, iat = struct.unpack_from('<5I', s.mem, p)
            if not name: break
            dll = s.z(s.base + name).lower(); t = ilt or iat; k = 0
            while (v := struct.unpack_from('<I', s.mem, t + 4 * k)[0]):
                s.imports[s.base + iat + 4 * k] = (dll, f'#{v & 0xffff}' if v >> 31 else s.z(s.base + v + 2)); k += 1
            p += 20
    def is_code(s, a): return any(lo <= a < hi for lo, hi in s.code)
    def u32(s, a): return struct.unpack_from('<I', s.mem, a - s.base)[0]
    def z(s, a): o = a - s.base; return s.mem[o:s.mem.index(0, o)].decode('latin1')
    def bytes(s, a, n): return bytes(s.mem[a - s.base:a - s.base + n])
