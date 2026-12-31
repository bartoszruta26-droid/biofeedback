#pragma once
#include <cmath>
#include <QOpenGLContext>
#include <QVector2D>
#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLFunctions>
#include <QPainter>
#include <memory>

namespace games {
// GLSL ES 1.00 / desktop compatibility. Only small strips and reward meshes
// are rasterized. No framebuffer copy or per-frame geometry upload.
class ArcadeGpu {
    QOpenGLShaderProgram program;
    QOpenGLBuffer mesh;
    QOpenGLVertexArrayObject vao;
public:
    bool initialize() {
        static const char *vertex = R"GLSL(
#ifdef GL_ES
precision mediump float;
#endif
attribute vec3 position;
attribute vec3 normal;
uniform vec2 anchor;
uniform vec2 scale;
uniform vec2 spin;
uniform float solid;
varying vec3 surface;
vec3 rotateGem(vec3 v) {
    vec2 p = vec2(dot(v.xz,spin),dot(v.xz,vec2(-spin.y,spin.x)));
    return vec3(p.x,0.96*v.y-0.28*p.y,0.28*v.y+0.96*p.y);
}
void main() {
    vec2 xy = position.xy;
    surface = position;
    if (solid > 0.5 && solid < 1.5) {
        vec3 v = rotateGem(position);
        surface = rotateGem(normal);
        xy = v.xy * (4.0/(4.0-v.z));
    }
    gl_Position = vec4(anchor+scale*xy,0.0,1.0);
}
)GLSL";
        static const char *fragment = R"GLSL(
#ifdef GL_ES
precision mediump float;
#endif
uniform vec4 tint;
uniform float solid;
uniform float phase;
varying vec3 surface;
void main() {
    if (solid > 1.5) {
        float r2 = dot(surface.xy,surface.xy);
        if (r2 > 1.0) discard;
        vec3 n = vec3(surface.xy,sqrt(max(0.0,1.0-r2)));
        float diffuse = max(0.0,dot(n,vec3(-0.48,0.64,0.60)));
        float highlight = pow(max(0.0,dot(n,vec3(-0.27,0.36,0.89))),24.0);
        float rim = smoothstep(0.69,0.94,r2);
        vec3 rgb = tint.rgb*(0.54+0.58*diffuse)+vec3(highlight+0.35*rim);
        gl_FragColor = vec4(rgb,tint.a*(1.0-smoothstep(0.86,1.0,r2)));
    } else if (solid > 0.5) {
        float key = max(0.0,dot(surface,vec3(-0.48,0.64,0.60)));
        float flash = pow(max(0.0,dot(surface,vec3(-0.27,0.36,0.89))),16.0);
        gl_FragColor = vec4(tint.rgb*(0.52+0.60*key)+vec3(flash),tint.a);
    } else {
        float wave = abs(fract(phase-abs(surface.y)*1.6)-0.5);
        float beam = 1.0-smoothstep(0.0,0.28,wave);
        float fade = 1.0-smoothstep(0.65,1.0,abs(surface.y));
        gl_FragColor = vec4(tint.rgb+vec3(beam*0.4),tint.a*fade*(0.3+0.7*beam));
    }
}
)GLSL";
        if (!program.addShaderFromSourceCode(QOpenGLShader::Vertex,vertex) ||
            !program.addShaderFromSourceCode(QOpenGLShader::Fragment,fragment)) return false;
        program.bindAttributeLocation("position",0);
        program.bindAttributeLocation("normal",1);
        if (!program.link() || !vao.create() || !mesh.create()) return false;
        struct Vertex { float x,y,z,nx,ny,nz; };
        Vertex data[28] = {{-1,-1,0,0,0,0},{1,-1,0,0,0,0},
                           {-1,1,0,0,0,0},{1,1,0,0,0,0}};
        int index = 4;
        for (int x : {-1,1}) for (int y : {-1,1}) for (int z : {-1,1}) {
            const auto append = [&](float a,float b,float c) {
                data[index++] = {a,b,c,x*0.57735f,y*0.57735f,z*0.57735f};
            };
            append(x,0,0);
            if (x*y*z>0) { append(0,y,0); append(0,0,z); }
            else { append(0,0,z); append(0,y,0); }
        }
        QOpenGLVertexArrayObject::Binder scope(&vao);
        if (!mesh.bind()) return false;
        mesh.setUsagePattern(QOpenGLBuffer::StaticDraw);
        mesh.allocate(data,sizeof(data));
        const bool ok = mesh.size() == int(sizeof(data));
        for (int i=0;i<2;++i) {
            program.enableAttributeArray(i);
            program.setAttributeBuffer(i,GL_FLOAT,i*3*sizeof(float),3,sizeof(Vertex));
        }
        mesh.release();
        return ok;
    }

    bool draw(QPainter& painter, QSize size, bool gem, float time, float extent, QColor color,
              const QPointF* center = nullptr) {
        if (size.isEmpty() || extent <= 0) return false;
        painter.beginNativePainting();
        auto* gl = QOpenGLContext::currentContext()->functions();
        const bool bound = program.bind();
        if (bound) {
            QOpenGLVertexArrayObject::Binder scope(&vao);
            gl->glDisable(GL_DEPTH_TEST);
            gl->glDisable(GL_SCISSOR_TEST);
            gl->glEnable(GL_BLEND);
            gl->glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
            if (gem) {
                gl->glEnable(GL_CULL_FACE);
                gl->glFrontFace(GL_CCW);
                gl->glCullFace(GL_BACK);
            } else gl->glDisable(GL_CULL_FACE);
            const bool sphere = center && !gem;
            program.setUniformValue("solid",sphere ? 2.f : (gem ? 1.f : 0.f));
            program.setUniformValue("phase",time);
            program.setUniformValue("tint",color);
            program.setUniformValue("scale",QVector2D(((gem || sphere) ? 2*extent : 8.f)/size.width(),
                                                       (gem || sphere) ? 2*extent/size.height() : extent));
            const float angle = time*4.712389f;
            for (float side : {-1.f,1.f}) {
                const QVector2D anchor = center
                    ? QVector2D(2*center->x()/size.width()-1,1-2*center->y()/size.height())
                    : QVector2D(side*(gem ? .89f : 1-4.f/size.width()),gem ? .04f : 0.f);
                program.setUniformValue("anchor",anchor);
                program.setUniformValue("spin",QVector2D(std::cos(angle),side*std::sin(angle)));
                gl->glDrawArrays(gem ? GL_TRIANGLES : GL_TRIANGLE_STRIP,gem ? 4 : 0,gem ? 24 : 4);
                if (center) break;
            }
            gl->glDisable(GL_CULL_FACE);
            gl->glDisable(GL_BLEND);
            program.release();
        }
        painter.endNativePainting();
        return bound;
    }
};
}
