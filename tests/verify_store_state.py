#!/usr/bin/env python3
"""Replay 11 complete original render-state functions across MP, ZM, and SP against authored code."""
import ctypes as C
import mmap,pathlib,struct,subprocess,sys,tempfile
from verify_store_render_release import reader,SPECS,ROOT
from verify_store_extra_cam import relocate

SPECS_STATE={
    'mp':{
        'fns':[
            (0x764f20,0x000,156,4),
            (0x764fc0,0x0a0,248,0),
            (0x766f00,0x1a0,482,3),
            (0x7670f0,0x390,165,1),
            (0x7645e0,0x440,0x1e6,7),
            (0x7647d0,0x640,0x2ef,17),
            (0x766cc0,0x940,0x104,5),
            (0x766dd0,0xa60,0x12e,4),
            (0x764d30,0xba0,0x1ed,11),
            (0x7230b0,0xda0,0x81,0),
            (0x766bc0,0xe40,0xf3,1),
        ],
        'fixed':{
            0x282e5f8:0x1000,0x27e6fc0:0x1008,0x27e7048:0x1010,0x27e6fa8:0x1018,0x27e7078:0x1020,0x27e7000:0x1028,0x27e70b0:0x1030,0x27e70e8:0x1038,0x27e7018:0x1040,0x8a7dc0:0x1048,0x8a7dd8:0x1050,
            0x2c3f790:0x1100,0x2c404f0:0x1a00,
            0x870a4e:0x2b00,0x870aa2:0x2b20,
            0x766cc0:0x940,0x7230b0:0xda0,
            0x9b3820:0x2c00,0x9b4380:0x2c04,0x9b42ec:0x2c08,0x9b3678:0x2c0c,0x9b4b10:0x2c10,
        },
        'ranges':[
            (0x91e100,64,0x2c40),
            (0x919200,211*4,0x2c80),
            (0x91df20,0x230,0x3000),
        ],
    },
    'zm':{
        'fns':[
            (0x762a60,0x000,156,4),
            (0x762b00,0x0a0,248,0),
            (0x764a40,0x1a0,482,3),
            (0x764c30,0x390,165,1),
            (0x762120,0x440,0x1e6,7),
            (0x762310,0x640,0x2ef,17),
            (0x764800,0x940,0x104,5),
            (0x764910,0xa60,0x12e,4),
            (0x762870,0xba0,0x1ed,11),
            (0x720c60,0xda0,0x81,0),
            (0x764700,0xe40,0xf3,1),
        ],
        'fixed':{
            0x282c678:0x1000,0x27e5040:0x1008,0x27e50c8:0x1010,0x27e5028:0x1018,0x27e50f8:0x1020,0x27e5080:0x1028,0x27e5130:0x1030,0x27e5168:0x1038,0x27e5098:0x1040,0x8a5dc0:0x1048,0x8a5dd8:0x1050,
            0x2c3d810:0x1100,0x2c3e570:0x1a00,
            0x86e53e:0x2b00,0x86e592:0x2b20,
            0x764800:0x940,0x720c60:0xda0,
            0x9b1620:0x2c00,0x9b2178:0x2c04,0x9b20e4:0x2c08,0x9b1468:0x2c0c,0x9b2910:0x2c10,
        },
        'ranges':[
            (0x91c100,64,0x2c40),
            (0x917200,211*4,0x2c80),
            (0x91bf20,0x230,0x3000),
        ],
    },
    'sp':{
        'fns':[
            (0x60ac80,0x000,156,4),
            (0x60ad20,0x0a0,248,0),
            (0x60cd20,0x1a0,482,3),
            (0x60cf10,0x390,165,1),
            (0x60a340,0x440,0x1e6,7),
            (0x60a530,0x640,0x2ef,17),
            (0x60ca20,0x940,0x104,5),
            (0x60cbf0,0xa60,0x12e,4),
            (0x60aa90,0xba0,0x1ed,11),
            (0x5ac5a0,0xda0,0x81,0),
            (0x60c920,0xe40,0xf3,1),
        ],
        'fixed':{
            0x23bdd78:0x1000,0x2369ba0:0x1008,0x2369ce8:0x1010,0x2369b20:0x1018,0x2369c28:0x1020,0x2369be8:0x1028,0x2369c90:0x1030,0x2369d00:0x1038,0x2369c00:0x1040,0x738d10:0x1048,0x738d08:0x1050,
            0x27cfa60:0x1100,0x27d74f0:0x1a00,
            0x70390e:0x2b00,0x703962:0x2b20,
            0x60ca20:0x940,0x5ac5a0:0xda0,
            0x819d88:0x2c00,0x81a830:0x2c04,0x81a7bc:0x2c08,0x819c1c:0x2c0c,0x81b040:0x2c10,
        },
        'ranges':[
            (0x79dcb0,64,0x2c40),
            (0x7994d0,211*4,0x2c80),
            (0x79db40,6*16,0x3000),
            (0x79dc60,5*16,0x3080),
            (0x79dad0,3*16,0x30d0),
            (0x79db10,3*16,0x3100),
            (0x79dba0,7*16,0x3130),
            (0x79dc10,4*16,0x31b0),
        ],
    },
}

def main():
    folder=pathlib.Path(sys.argv[1]);p=C.c_void_p;u=C.c_uint
    with tempfile.TemporaryDirectory() as tmp:
        so=pathlib.Path(tmp)/'probe.so'
        subprocess.run(['g++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-DT6_STORE','-I'+str(ROOT/'tests/store_state_shim'),'-I'+str(ROOT/'include'),str(ROOT/'src/gfx_d3d/r_state_store.cpp'),str(ROOT/'tests/store_state_probe.cpp'),'-o',str(so)],check=True)
        lib=C.CDLL(str(so));lib.MockState.argtypes=[u];lib.MockState.restype=p;lib.StateCaptureSize.restype=u;lib.RunState.argtypes=[p,p]+[u]*6+[p];lib.RunState.restype=None
        ref10=None;ref_mp_zm=None
        for mode,spec in SPECS_STATE.items():
            path=folder/('t6'+mode+'.exe');read=reader(path,SPECS[mode][0]);mem=mmap.mmap(-1,0x4000,prot=mmap.PROT_READ|mmap.PROT_WRITE|mmap.PROT_EXEC)
            fixed=spec['fixed'];ranges=spec['ranges']
            def translate(t):
                if t in fixed:return fixed[t]
                for r_start,r_len,r_dst in ranges:
                    if r_start<=t<r_start+r_len:return r_dst+(t-r_start)
                raise ValueError(hex(t))
            norms=[]
            for start,off,size,expected in spec['fns']:
                code,norm,n=relocate(path,read,start,size,off,translate);assert n==expected,(mode,hex(start),n);mem[off:off+len(code)]=code;norms.append(norm)
            if ref10 is not None:assert ref10==(norms[:5]+norms[6:]),mode
            ref10=(norms[:5]+norms[6:])
            if mode in ('mp','zm'):
                if ref_mp_zm is not None:assert ref_mp_zm==norms[5:6],mode
                ref_mp_zm=norms[5:6]
            for r_start,r_len,r_dst in ranges:
                mem[r_dst:r_dst+r_len]=read(r_start,r_len)
            assert struct.unpack('<16f',mem[0x2c40:0x2c80])==(1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
            mem[0x2c00:0x2c20]=struct.pack('<8f',1.0,-2.0,-0.5,0.5,-1.0,1.0,0.0,1.0)
            struct.pack_into('<Q',mem,0x1048,lib.MockState(0))
            struct.pack_into('<Q',mem,0x1050,lib.MockState(1))
            for i,slot in [(2,0x2b00),(3,0x2b20)]:
                mem[slot:slot+12]=b'\x48\xb8'+struct.pack('<Q',lib.MockState(i))+b'\xff\xe0'
            base=C.addressof(C.c_char.from_buffer(mem));o=C.create_string_buffer(lib.StateCaptureSize());n=C.create_string_buffer(lib.StateCaptureSize());cases=0
            for kind,(_,off,__,___) in enumerate(spec['fns']):
                seeds=range(128) if kind<4 else range(32)
                for seed in seeds:
                    for mode_arg in (0,1,2,3,7,11):
                        for pattern in (0,1,17,35,70,127):
                            args=(kind,seed,mode_arg,seed&255,pattern,seed%17)
                            lib.RunState(base+off,base+0x1000,*args,o);lib.RunState(None,base+0x1000,*args,n)
                            if not(o.raw==n.raw and struct.unpack_from('<I',o.raw,4)[0]==0):
                                d=[i for i in range(0,len(o.raw),4) if o.raw[i:i+4]!=n.raw[i:i+4]]
                                raise AssertionError((mode,args,[(hex(i),o.raw[i:i+4].hex(),n.raw[i:i+4].hex(),struct.unpack_from('<f',o.raw,i)[0],struct.unpack_from('<f',n.raw,i)[0]) for i in d[:12]]))
                            cases+=1
            mem.close();print(mode,cases,'complete state comparisons passed',flush=True)
if __name__=='__main__':main()
