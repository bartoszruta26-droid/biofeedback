"""Run with EGL_PLATFORM=surfaceless python3 tests/arcade_gpu_smoke.py on Mesa."""
import ctypes as c
from pathlib import Path
import math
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
texture = c.c_uint()
gl.glGenTextures(1,c.byref(texture))
gl.glBindTexture(0x0de1,texture)
gl.glTexParameteri(0x0de1,0x2801,0x2601)
pixels = []
for y in range(64):
    for x in range(64):
        a,b = x*math.tau/64,y*math.tau/64
        cross = math.cos(3*a+2*b)
        dx = .58*math.cos(a)*math.sin(b)+.36*cross
        dy = .58*math.sin(a)*math.cos(b)+.24*cross
        height = .58*math.sin(a)*math.sin(b)+.12*math.sin(3*a+2*b)
        pixels.extend((round(128-127*dx),round(128-127*dy),round(128+180*height),255))
gl.glTexImage2D(0x0de1,0,0x1908,64,64,0,0x1908,0x1401,(c.c_ubyte*len(pixels))(*pixels))
uniform('lamp',-.48,.64,.60)
uniform('environmentType',0)
uniform('balanced',0)
uniform('materialOffset',0,0)
uniform('waterAspect',1.65)
uniform('strength',1)
uniform('focus',0,0)
uniform('anchor',0,0)
uniform('scale',0.9,0.9)
uniform('tint',1,0.7,0.2,1)
uniform('spin',1,0)
data = (c.c_float*12)(-1,-1,0,1,-1,0,-1,1,0,1,1,0)
gl.glEnableVertexAttribArray(0)
gl.glVertexAttribPointer(0,3,0x1406,0,0,data)
gl.glVertexAttrib3f(1,*map(c.c_float,(-0.48,0.64,0.6)))
def render(solid,phase,particle_count=48):
    uniform('solid',solid)
    uniform('phase',phase)
    gl.glClear(0x4000)
    if solid in (4,5):
        gl.glDrawArrays(4,0,particle_count*3)
    elif solid == 1:
        gl.glDrawArrays(4,0,24)
    else:
        gl.glDrawArrays(5,0,4)
    pixels = (c.c_ubyte*(64*64*4))()
    gl.glReadPixels(0,0,64,64,0x1908,0x1401,pixels)
    assert gl.glGetError()==0
    if solid != 6:
        assert max(pixels[::4])>100
    return bytes(pixels)
strip = render(0,0)
assert strip != render(0,0.5)
uniform('strength',0)
assert strip != render(0,0)
uniform('strength',1)
def shadow_center(x):
    uniform('lamp',x,.64,.60)
    # White background, compare the centroid of the darkened pixels.
    gl.glClearColor(*map(c.c_float,(1,1,1,1)))
    gl.glEnable(0x0be2)
    gl.glBlendFunc(0x0302,0x0303)
    weights = [255-v for v in render(6,0)[::4]]
    gl.glDisable(0x0be2)
    gl.glClearColor(*map(c.c_float,(0,0,0,0)))
    return sum(i%64*w for i,w in enumerate(weights))/sum(weights)
assert shadow_center(.48) < 32 < shadow_center(-.48)

# The projected shadow should cross the ball as the lamp changes sides.
def ball_shadow(x):
    uniform('lamp',x,.64,.60)
    gl.glClearColor(*map(c.c_float,(1,1,1,1)))
    gl.glEnable(0x0be2)
    image = render(2,0)
    gl.glDisable(0x0be2)
    gl.glClearColor(*map(c.c_float,(0,0,0,0)))
    return sum(255-image[4*(64*y+47)] for y in range(13,20))
assert ball_shadow(-.48) > ball_shadow(.48)
uniform('lamp',-.48,.64,.60)
sphere = render(2,0)
uniform('materialOffset',.25,.25)
assert sphere != render(2,0)
uniform('materialOffset',1,1)
assert sphere == render(2,0)
uniform('materialOffset',0,0)
def red(x,y):
    return sphere[4*(64*y+x)]
assert red(32,32) > 160 and red(6,6) == 0
assert red(24,42) > red(44,20)
gl.glEnable(0x0be2)  # GL_BLEND
gl.glBlendFunc(0x0302,0x0303)
water = render(3,0)
# Compare rendered reflections for opposite light directions.
uniform('lamp',.48,.64,.60)
assert water != render(3,0)
uniform('lamp',-.48,.64,.60)
uniform('balanced',1)
surface_band = render(3,0)
assert surface_band != water and surface_band != render(3,.25)
uniform('balanced',0)
assert water != render(3,0.25)
uniform('waterAspect',7.0)
assert water != render(3,0)
uniform('waterAspect',1.65)
uniform('focus',-.55,.35)
assert water != render(3,0)
uniform('focus',0,0)
uniform('strength',0)
assert water != render(3,0)
uniform('strength',1)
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
profiles = []
for environment in range(5):
    uniform('environmentType',environment)
    assert render(4,0) == render(4,1)
    profiles.append(render(4,.21,12 if environment == 4 else 48))
    assert profiles[-1] != render(4,.21,6 if environment == 4 else 18)
assert len(set(profiles)) == 5
uniform('environmentType',0)
fixed = render(4,0)
uniform('lamp',.48,.64,.60)
assert fixed != render(4,0)
uniform('lamp',-.48,.64,.60)
uniform('focus',.75,-.4)
assert fixed != render(4,0)
uniform('focus',0,0)
def spread(frame):
    return sum((x-32)**2+(y-32)**2 for y in range(64) for x in range(64)
               if frame[4*(64*y+x)]>30)
assert spread(render(5,0.75)) > spread(render(5,0.1))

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
flat = pixels.copy()
flat[2::4] = [128]*(64*64)
def replace_map(values):
    gl.glTexSubImage2D(0x0de1,0,0,0,64,64,0x1908,0x1401,(c.c_ubyte*len(values))(*values))
replace_map(flat)
assert first != render(1,0)
replace_map(pixels)
assert first == render(1,0)
uniform('strength',0)
assert first != render(1,0)
uniform('strength',1)
uniform('lamp',.48,.64,.60)
assert first != render(1,0)
uniform('lamp',-.48,.64,.60)
uniform('spin',0.8,0.6)
assert first != render(1,0)
print("Shader compile, link and pixel checks passed")
