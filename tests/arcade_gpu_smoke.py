"""Run with EGL_PLATFORM=surfaceless python3 tests/arcade_gpu_smoke.py on Mesa."""
import ctypes as c
from pathlib import Path
import itertools
import re

egl = c.CDLL("libEGL.so.1")
gl = c.CDLL("libGLESv2.so.2")
for fn in [egl.eglGetDisplay, egl.eglCreateContext, egl.eglCreatePbufferSurface]:
    fn.restype = c.c_void_p
def ints(*values):
    return (c.c_int * len(values))(*values)

display = c.c_void_p(egl.eglGetDisplay(0))
assert egl.eglInitialize(display,None,None)
assert egl.eglBindAPI(0x30a0)
config, count = c.c_void_p(), c.c_int()
assert egl.eglChooseConfig(display,ints(0x3033,1,0x3040,4,0x3024,8,0x3038),
                           c.byref(config),1,c.byref(count)) and count.value
ctx = c.c_void_p(egl.eglCreateContext(display,config,None,ints(0x3098,2,0x3038)))
surface = c.c_void_p(egl.eglCreatePbufferSurface(display,config,ints(0x3057,64,0x3056,64,0x3038)))
assert egl.eglMakeCurrent(display,surface,surface,ctx)
gl.glGetString.restype = c.c_char_p
print(gl.glGetString(0x1f01),gl.glGetString(0x1f02))
src = (Path(__file__).resolve().parents[1]/'include/games/ArcadeGpu.hpp').read_text()
program = gl.glCreateProgram()
log = c.create_string_buffer(4096)
ok = c.c_int()
for kind, code in zip([0x8b31,0x8b30],re.findall(r'R"GLSL\((.*?)\)GLSL"',src,re.S)):
    shader = gl.glCreateShader(kind)
    gl.glShaderSource(shader,1,c.byref(c.c_char_p(code.encode())),None)
    gl.glCompileShader(shader)
    gl.glGetShaderiv(shader,0x8b81,c.byref(ok))
    gl.glGetShaderInfoLog(shader,len(log),None,log)
    assert ok.value,log.value
    gl.glAttachShader(program,shader)
gl.glBindAttribLocation(program,0,b'position')
gl.glBindAttribLocation(program,1,b'normal')
gl.glLinkProgram(program)
gl.glGetProgramiv(program,0x8b82,c.byref(ok))
gl.glGetProgramInfoLog(program,len(log),None,log)
assert ok.value, log.value
gl.glUseProgram(program)
def uniform(name,*args):
    location = gl.glGetUniformLocation(program,name.encode())
    assert location >= 0
    getattr(gl,'glUniform%df'%len(args))(location,*map(c.c_float,args))
uniform('anchor',0,0)
uniform('scale',0.9,0.9)
uniform('tint',1,0.7,0.2,1)
uniform('spin',1,0)
data = (c.c_float*12)(-1,-1,0,1,-1,0,-1,1,0,1,1,0)
gl.glEnableVertexAttribArray(0)
gl.glVertexAttribPointer(0,3,0x1406,0,0,data)
gl.glVertexAttrib3f(1,*map(c.c_float,(-0.48,0.64,0.6)))
def render(solid,phase):
    uniform('solid',solid)
    uniform('phase',phase)
    gl.glClear(0x4000)
    if solid == 4:
        gl.glDrawArrays(4,0,144)
    elif solid == 1:
        gl.glDrawArrays(4,0,24)
    else:
        gl.glDrawArrays(5,0,4)
    pixels = (c.c_ubyte*(64*64*4))()
    gl.glReadPixels(0,0,64,64,0x1908,0x1401,pixels)
    assert gl.glGetError()==0 and max(pixels[::4])>100
    return bytes(pixels)
assert render(0,0)!=render(0,0.5)
sphere = render(2,0)
def red(x,y):
    return sphere[4*(64*y+x)]
assert red(32,32) > 160 and red(6,6) == 0
assert red(24,42) > red(44,20)
gl.glEnable(0x0be2)  # GL_BLEND
gl.glBlendFunc(0x0302,0x0303)
assert render(3,0) != render(3,0.25)
particles = []
for i in range(48):
    for x,y in [(-1.73,-1),(1.73,-1),(0,2)]:
        particles.extend((((i*73+11)%101)/101,((i*i*13+i*5+17)%103)/103,
                          (i%3)*0.5,x,y,0))
seeds = (c.c_float*len(particles))(*particles)
gl.glEnableVertexAttribArray(1)
gl.glVertexAttribPointer(0,3,0x1406,0,24,seeds)
gl.glVertexAttribPointer(1,3,0x1406,0,24,c.byref(seeds,12))
uniform('spin',0.045,0.045)
assert render(4,0) != render(4,0.1)
assert render(4,0) == render(4,1)
gl.glDisable(0x0be2)
uniform('spin',1,0)
vertices = []
for x,y,z in itertools.product((-1,1),repeat=3):
    axes = [(x,0,0),(0,y,0),(0,0,z)]
    if x*y*z < 0:
        axes.reverse()
    for pos in axes:
        vertices.extend((*pos,x*0.57735,y*0.57735,z*0.57735))
mesh = (c.c_float*len(vertices))(*vertices)
gl.glEnableVertexAttribArray(1)
gl.glVertexAttribPointer(0,3,0x1406,0,24,mesh)
gl.glVertexAttribPointer(1,3,0x1406,0,24,c.byref(mesh,12))
gl.glEnable(0x0b44)
first = render(1,0)
uniform('spin',0.8,0.6)
assert first != render(1,0)
print("Shader compile, link and pixel checks passed")
