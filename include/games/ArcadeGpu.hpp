#pragma once
#include <cmath>
#include <QOpenGLTexture>
#include <QImage>
#include <QOpenGLContext>
#include <QVector2D>
#include <QVector3D>
#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLFunctions>
#include <QPainter>
#include <memory>

namespace games {
// GLSL ES 1.00 / desktop compatibility. One seamless normal map per context.
class ArcadeGpu {
    QOpenGLShaderProgram program;
    QOpenGLBuffer mesh;
    std::unique_ptr<QOpenGLTexture> relief;
    bool createRelief() {
        QImage tile(64,64,QImage::Format_RGBA8888);
        if (tile.isNull()) return false;
        // Derivatives of a periodic height field, packed as signed XY slopes.
        for (int y=0;y<64;++y) for (int x=0;x<64;++x) {
            const double a = x*6.28318530718/64, b = y*6.28318530718/64;
            const double cross = std::cos(3*a+2*b);
            const double dx = 0.58*std::cos(a)*std::sin(b)+0.36*cross;
            const double dy = 0.58*std::sin(a)*std::cos(b)+0.24*cross;
            // B carries the matching height, leaving alpha opaque on upload.
            const double height = .58*std::sin(a)*std::sin(b)+.12*std::sin(3*a+2*b);
            tile.setPixelColor(x,y,QColor(qRound(128-127*dx),qRound(128-127*dy),
                                         qRound(128+180*height)));
        }
        relief.reset(new QOpenGLTexture(tile,QOpenGLTexture::DontGenerateMipMaps));
        if (!relief->isStorageAllocated()) return false;
        relief->setWrapMode(QOpenGLTexture::Repeat);
        relief->setMinMagFilters(QOpenGLTexture::Linear,QOpenGLTexture::Linear);
        return true;
    }
    QOpenGLVertexArrayObject vao;
public:
    bool initialize() {
        static const char *vertex = R"GLSL(
#ifdef GL_ES
precision mediump float;
#endif
attribute vec3 position;
attribute vec3 normal;
uniform vec3 lamp;
uniform float environmentType;
uniform vec2 anchor;
uniform vec2 scale;
uniform vec2 spin;
uniform vec2 focus;
uniform float phase;
uniform float solid;
varying vec3 surface;
varying vec2 uv;
varying vec3 tangent;
vec3 rotateGem(vec3 v) {
    vec2 p = vec2(dot(v.xz,spin),dot(v.xz,vec2(-spin.y,spin.x)));
    return vec3(p.x,0.96*v.y-0.28*p.y,0.28*v.y+0.96*p.y);
}
void main() {
    vec2 xy = position.xy;
    float clipW = 1.0;
    surface = position;
    uv = position.xy;
    tangent = vec3(1.0,0.0,0.0);
    if (solid > 5.5) {
        // Project a contact patch opposite the light in local object units.
        xy *= vec2(1.35,0.52);
        xy -= lamp.xy * 0.62;
        xy.y -= 0.47;
    } else if (solid > 4.5) {
        // Reuse the static particle seeds for a radial burst with gravity.
        float a = position.x*6.2831853;
        float reach = (0.32+position.y*0.68)*(0.12+phase*(1.6-0.7*phase));
        xy = vec2(cos(a),sin(a))*reach + normal.xy*spin*(1.0+position.z);
        xy.y -= 0.38*phase*phase;
        surface = vec3(normal.xy,position.z);
    } else if (solid > 3.5) {
        // Static seed and depth, with three speed planes. One triangle per mote.
        float depth = position.z;
        vec2 velocity = vec2(-(1.0+depth*2.0),2.0);
        // Integral cycle counts keep the 96-second loop continuous.
        if (environmentType == 1.0) velocity = vec2(-1.0,4.0+depth*6.0);
        if (environmentType == 2.0) velocity = vec2(-1.0,-2.0-depth*4.0);
        if (environmentType == 3.0) velocity = vec2(-2.0-depth*2.0,-1.0);
        if (environmentType == 4.0) velocity = vec2(-1.0,0.0);
        vec2 drift = fract(phase)*velocity;
        // Camera motion shifts near particles more than distant ones.
        float cycle = fract(fract(phase)*4.0+position.y);
        vec2 sway = vec2(sin(cycle*6.2831853),cos(cycle*6.2831853));
        // Camera translation scales with inverse distance. Keep timing games subtle.
        float inverseZ = 1.0/(1.0-0.64*depth);
        float parallax = environmentType == 4.0 ? 0.012 : 0.036;
        // Camera translation plus depth-dependent expansion towards the viewer.
        vec2 camera = focus*parallax*inverseZ;
        float approach = environmentType == 4.0 ? 0.0 : depth*0.10*dot(focus,focus);
        vec2 seed = fract(position.xy+drift+sway*(0.004+0.014*depth)-camera);
        vec2 screen = seed*2.0-1.0;
        screen *= 1.0+approach;
        vec2 relative = screen-focus;
        float proximity = max(0.0,1.0-length(relative));
        // Depth-dependent eddy around the moving focus. Preserve the quiet HUD.
        if (environmentType != 4.0) {
            float turn = proximity*proximity*(0.14+depth*0.52);
            screen += vec2(-relative.y,relative.x)*turn;
        }
        vec2 footprint = normal.xy*spin*(1.0+depth+0.42*proximity+approach);
        // Keep the depth lighting constant across each triangle.
        tangent = vec3(screen,proximity);
        if (environmentType == 2.0) footprint.y *= 1.0+depth*1.6;
        if (environmentType == 1.0) footprint *= 1.45;
        xy = screen + footprint;
        surface = vec3(normal.xy,depth);
        // Fade at the wrap boundary and keep each mote on its own cycle.
        uv = vec2(smoothstep(0.0,0.09,1.0-max(abs(screen.x),abs(screen.y))),
                  0.68+0.16*sway.x+0.16*proximity);
    } else if (solid > 1.5 && solid < 2.5) {
        // Leave room for the shadow without changing the visible ball radius.
        xy *= 1.48;
        surface.xy = xy;
        uv = xy;
    } else if (solid > 0.5 && solid < 1.5) {
        vec3 v = rotateGem(position);
        surface = rotateGem(normal);
        vec3 axis = normalize(vec3(normal.z,0.0,-normal.x));
        tangent = rotateGem(axis);
        uv = vec2(dot(position,axis),dot(position,cross(normal,axis)));
        // Preserve homogeneous depth for perspective-correct material sampling.
        clipW = 1.0-0.25*v.z;
        xy = v.xy;
    }
    gl_Position = vec4(anchor*clipW+scale*xy,0.0,clipW);
}
)GLSL";
        static const char *fragment = R"GLSL(
#ifdef GL_ES
precision mediump float;
#endif
uniform vec4 tint;
uniform sampler2D reliefMap;
uniform float environmentType;
uniform float waterAspect;
uniform float balanced;
uniform vec2 materialOffset;
uniform vec2 spin;
uniform vec3 lamp;
uniform vec2 focus;
uniform float strength;
varying vec2 uv;
varying vec3 tangent;
vec2 slopes(vec2 st) {
    return (texture2D(reliefMap,st).rg*2.0-1.0)*strength;
}
uniform float solid;
uniform float phase;
varying vec3 surface;
void main() {
    if (solid > 5.5) {
        float widthFactor = 0.74+0.18*abs(spin.x*spin.x-spin.y*spin.y);
        vec2 offset = vec2(surface.x/widthFactor,surface.y);
        float distance2 = dot(offset,offset);
        // The soft penumbra grows on the side facing away from the light.
        float penumbra = clamp(0.5-0.5*dot(surface.xy,lamp.xy),0.0,1.0);
        float shade = 1.0-smoothstep(0.06,0.70+0.30*penumbra,distance2);
        float contact = 1.0-smoothstep(0.0,0.26,distance2);
        gl_FragColor = vec4(0.015,0.035,0.075,tint.a*(shade*0.42+contact*0.26));
    } else if (solid > 3.5) {
        float glow = 1.0-smoothstep(0.0,1.0,dot(surface.xy,surface.xy));
        if (solid < 4.5) {
            if (environmentType == 1.0) {
                float ring = abs(dot(surface.xy,surface.xy)-0.50);
                float glint = max(0.0,dot(surface.xy,lamp.xy));
                glow = (1.0-smoothstep(0.02,0.42,ring))*(0.52+glint);
            } else if (environmentType == 2.0) {
                float streak = 1.0-smoothstep(0.0,0.23,abs(surface.x));
                glow *= 1.0-0.65*abs(surface.y)+0.4*streak*surface.z;
            }
            float facing = clamp(dot(tangent.xy,lamp.xy)*0.5+0.5,0.0,1.0);
            float light = 0.72+0.36*facing+0.24*tangent.z;
            glow *= uv.x*uv.y*light;
        } else glow *= 1.0-smoothstep(0.55,1.0,phase);
        gl_FragColor = vec4(tint.rgb,tint.a*glow*(0.5+0.5*surface.z));
    } else if (solid > 2.5) {
        if (balanced > 0.5) {
            // One filtered lookup on the narrow surface strip.
            vec3 wave = texture2D(reliefMap,uv*vec2(4.0,0.75)+vec2(phase,-phase)).rgb;
            float glint = max(0.0,dot(wave.rg*2.0-1.0,lamp.xy));
            float line = abs(surface.y-0.48+(wave.b-0.5)*0.45);
            float light = (1.0-smoothstep(0.0,0.17,line))*(0.6+glint);
            gl_FragColor = vec4(tint.rgb,tint.a*(light+glint*(surface.y+1.0)*0.24));
            return;
        }
        float t = phase*6.2831853;
        // Use both packed height channels instead of three per-pixel sine calls.
        vec3 swell = texture2D(reliefMap,uv*vec2(4.0,2.0)+vec2(phase,-phase)).rgb;
        vec2 flow = (swell.rg*2.0-1.0)*strength;
        // Cross-current at a different scale and speed, still one render pass.
        vec3 current = texture2D(reliefMap,uv*vec2(7.0,3.0)+vec2(-2.0*phase,phase)).rgb;
        flow += 0.48*(current.rg*2.0-1.0)*strength;
        float ripple = (swell.b+current.b-1.0)*2.8;
        vec2 delta = surface.xy-focus;
        delta.x *= waterAspect;
        float radial = length(delta);
        float envelope = 1.0-smoothstep(0.02,0.54,radial);
        float wake = 0.0;
        if (radial < 0.54)
            wake = envelope*sin(46.0*radial-4.0*t);
        // Two diverging foam ridges trail the focus, fading with distance.
        float behind = max(-delta.x,0.0);
        float wakeLine = abs(abs(delta.y+0.035*flow.x)-0.30*behind);
        float spray = (1.0-smoothstep(0.0,0.075,wakeLine))
                      *smoothstep(0.0,0.12,behind)*(1.0-smoothstep(0.12,0.85,behind));
        flow += delta*(wake*0.55/max(radial,0.035));
        vec3 waterNormal = normalize(vec3(flow,1.0));
        float caustic = max(0.0,dot(waterNormal,lamp));
        float crest = smoothstep(0.9,1.9,ripple+flow.x)*0.75 + 0.35*caustic*caustic;
        // Broad sky reflection and a narrow highlight, with no extra texture reads.
        float fresnel = 1.0-waterNormal.z;
        float sunlight = pow(caustic,12.0);
        float sky = smoothstep(-0.2,0.9,surface.y+0.18*flow.y);
        vec3 reflection = mix(tint.rgb,vec3(0.72,0.93,1.0),sky);
        // A broken shaft of light follows the projected sun on the waves.
        float sunPath = abs(surface.x-lamp.x*0.68+0.12*flow.x);
        float shaft = (1.0-smoothstep(0.0,0.09+0.14*sky,sunPath))*caustic;
        reflection = mix(reflection,vec3(1.0,0.91,0.72),shaft);
        crest += 0.4*shaft;
        crest += fresnel*(0.2+0.35*sky);
        // Narrow foam lines follow the disturbed normal field.
        float foam = smoothstep(1.15,1.65,ripple+flow.y)*envelope*max(wake,0.0);
        // Height-dependent light bands under the surface.
        float band = abs(swell.b-0.5+0.16*ripple);
        crest += spray*(0.25+0.65*swell.b)+foam*0.65 + (1.0-smoothstep(0.01,0.085,band))*caustic*0.45*strength;
        gl_FragColor = vec4(mix(reflection,vec3(1.0),sunlight),
                            tint.a*(crest+sunlight*0.65+0.38*max(wake,0.0))*(0.5+0.5*surface.y));
    } else if (solid > 1.5) {
        float r2 = dot(surface.xy,surface.xy);
        vec2 shadow = surface.xy+lamp.xy*0.43;
        shadow.y = (shadow.y+0.22)*1.13;
        float shade = 0.52*(1.0-smoothstep(0.32,1.0,dot(shadow,shadow)));
        if (r2 > 1.0) {
            if (shade <= 0.0) discard;
            gl_FragColor = vec4(0.01,0.025,0.055,shade*tint.a);
            return;
        }
        vec3 n = vec3(surface.xy,sqrt(max(0.0,1.0-r2)));
        // Project the texture perturbation onto the sphere tangent plane.
        vec3 grain = texture2D(reliefMap,uv+materialOffset).rgb;
        float reliefScale = 0.15+0.08*grain.b;
        vec3 bump = vec3((grain.rg*2.0-1.0)*strength*reliefScale,0.0);
        n = normalize(n+bump-n*dot(n,bump));
        float diffuse = max(0.0,dot(n,lamp));
        float highlight = pow(max(0.0,dot(n,normalize(lamp+vec3(0,0,1)))),24.0);
        highlight *= 1.0+strength*0.5*(grain.b-0.5);
        float rim = smoothstep(0.69,0.94,r2);
        float bounce = max(0.0,dot(n,vec3(-lamp.xy,lamp.z)));
        vec3 rgb = tint.rgb*(0.49+0.58*diffuse)+vec3(highlight+0.35*rim)
                   +vec3(0.05,0.12,0.18)*bounce*bounce;
        float cover = 1.0-smoothstep(0.86,1.0,r2);
        float alpha = cover+(1.0-cover)*shade;
        gl_FragColor = vec4(mix(vec3(0.01,0.025,0.055),rgb,cover/max(alpha,0.001)),tint.a*alpha);
    } else if (solid > 0.5) {
        vec3 bitangent = cross(surface,tangent);
        vec3 material = texture2D(reliefMap,uv).rgb;
        float height = (material.b-0.5)*strength;
        vec2 view = vec2(tangent.z,bitangent.z);
        // Shift the detail sample in the rotated texture's tangent frame.
        vec2 displaced = uv + view*height*0.115;
        vec2 detail = vec2(displaced.y,-displaced.x)*2.0;
        vec2 fine = slopes(detail);
        vec2 slope = (material.rg*2.0-1.0)*strength*0.28 + vec2(-fine.y,fine.x)*0.10;
        vec3 n = normalize(surface+tangent*slope.x+bitangent*slope.y);
        float key = max(0.0,dot(n,lamp));
        vec3 halfway = normalize(lamp+vec3(0,0,1));
        float facet = max(0.0,dot(n,halfway));
        float grain = dot(bitangent,halfway);
        float flash = pow(facet,12.0)*max(0.0,1.0-3.0*grain*grain);
        float edge = pow(1.0-clamp(n.z,0.0,1.0),3.0);
        float reflected = max(0.0,dot(n,vec3(-lamp.xy,lamp.z)));
        vec3 cool = vec3(0.13,0.23,0.32)*(edge+0.58*reflected*reflected);
        vec2 tangentLight = vec2(dot(tangent,lamp),dot(bitangent,lamp));
        float cavity = max(0.0,-dot(slope,tangentLight));
        float occlusion = (1.0+min(height,0.0)*0.38)*(1.0-0.36*cavity);
        gl_FragColor = vec4(tint.rgb*(0.46+0.65*key)*occlusion+vec3(flash)+cool,tint.a);
    } else {
        float wave = abs(fract(phase-abs(surface.y)*1.6)-0.5);
        float beam = 1.0-smoothstep(0.0,0.28,wave);
        float fade = 1.0-smoothstep(0.65,1.0,abs(surface.y));
        vec2 relief = slopes(vec2(uv.x*0.25,uv.y*5.0));
        float bevel = dot(normalize(vec3(uv.x+relief.x,relief.y,1.0)),lamp);
        gl_FragColor = vec4(tint.rgb*(0.84+0.24*bevel)+vec3(beam*0.4),
                            tint.a*fade*(0.3+0.7*beam));
    }
}
)GLSL";
        if (!program.addShaderFromSourceCode(QOpenGLShader::Vertex,vertex) ||
            !program.addShaderFromSourceCode(QOpenGLShader::Fragment,fragment)) return false;
        program.bindAttributeLocation("position",0);
        program.bindAttributeLocation("normal",1);
        if (!program.link() || !createRelief() || !vao.create() || !mesh.create()) return false;
        struct Vertex { float x,y,z,nx,ny,nz; };
        Vertex data[28+48*3] = {{-1,-1,0,0,0,0},{1,-1,0,0,0,0},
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
        for (int i=0; i<48; ++i) {
            const float x = ((i*73+11)%101)/101.f, y = ((i*i*13+i*5+17)%103)/103.f;
            const float depth = (i%3)*0.5f;
            for (auto corner : {QVector2D(-1.73f,-1), QVector2D(1.73f,-1), QVector2D(0,2)})
                data[index++] = {x,y,depth,corner.x(),corner.y(),0};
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
              const QPointF* center = nullptr, const QRectF* field = nullptr, bool water = false, double seconds = 0,
              QPointF focus = QPointF(.5,.5), int environment = 0, bool balanced = false) {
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
            GLint previousUnit = 0, previousTexture = 0;
            const bool textured = water || !field;
            if (textured) {
                gl->glGetIntegerv(GL_ACTIVE_TEXTURE,&previousUnit);
                gl->glActiveTexture(GL_TEXTURE0);
                gl->glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousTexture);
                relief->bind();
            }
            program.setUniformValue("environmentType",float(environment));
            program.setUniformValue("balanced",balanced ? 1.f : 0.f);
            // Material rolls with the sphere instead of sliding across a fixed highlight.
            const float period = qMax(1.f,6.2831853f*extent);
            program.setUniformValue("materialOffset",center && !gem
                ? QVector2D(-std::fmod(center->x(),period)/period,std::fmod(center->y(),period)/period)
                : QVector2D(0,0));
            program.setUniformValue("focus",QVector2D(2*focus.x()-1,1-2*focus.y()));
            program.setUniformValue("reliefMap",0);
            program.setUniformValue("strength",1.f);
            const double angleLight = seconds*6.28318530718/12.0;
            const double x = center ? center->x()/size.width() : .5;
            const double y = center ? center->y()/size.height() : .5;
            const QVector3D light(-0.44+0.38*std::sin(angleLight)+(focus.x()-x)*0.52,
                                  0.58+0.17*std::cos(angleLight)+(y-focus.y())*0.36,0.69);
            program.setUniformValue("lamp",light.normalized());
            if (field) {
                program.setUniformValue("anchor",QVector2D(2*field->center().x()/size.width()-1,
                                                          1-2*field->center().y()/size.height()));
                program.setUniformValue("scale",QVector2D(field->width()/size.width(),field->height()/size.height()));
                program.setUniformValue("spin",QVector2D(2.8/field->width(),2.8/field->height()));
                if (water) {
                    if (balanced) {
                        const double band = qMin(32.0,field->height());
                        program.setUniformValue("anchor",QVector2D(2*field->center().x()/size.width()-1,
                            1-2*(field->top()+band*.5)/size.height()));
                        program.setUniformValue("scale",QVector2D(field->width()/size.width(),band/size.height()));
                    }
                    program.setUniformValue("waterAspect",float(field->width()/field->height()));
                    program.setUniformValue("solid",3.f);
                    program.setUniformValue("phase",float(std::fmod(time,6.f)/6.f));
                    program.setUniformValue("tint",QColor(98,239,250,86));
                    gl->glDrawArrays(GL_TRIANGLE_STRIP,0,4);
                }
                if (water && balanced) {
                    program.setUniformValue("anchor",QVector2D(2*field->center().x()/size.width()-1,
                                                              1-2*field->center().y()/size.height()));
                    program.setUniformValue("scale",QVector2D(field->width()/size.width(),field->height()/size.height()));
                }
                program.setUniformValue("solid",4.f);
                program.setUniformValue("phase",time/96.f);
                program.setUniformValue("tint",color);
                const int particles = environment == 4 ? (balanced ? 6 : 12) : (balanced ? 18 : 48);
                gl->glDrawArrays(GL_TRIANGLES,28,3*particles);
            } else {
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
                if (gem) {
                    program.setUniformValue("solid",6.f);
                    gl->glDrawArrays(GL_TRIANGLE_STRIP,0,4);
                    program.setUniformValue("solid",1.f);
                }
                gl->glDrawArrays(gem ? GL_TRIANGLES : GL_TRIANGLE_STRIP,gem ? 4 : 0,gem ? 24 : 4);
                if (center) break;
            }
            if (gem && !center) {
                gl->glDisable(GL_CULL_FACE);
                const float reach = qMin(68.f,0.12f*size.width());
                program.setUniformValue("solid",5.f);
                program.setUniformValue("scale",QVector2D(2*reach/size.width(),2*reach/size.height()));
                program.setUniformValue("spin",QVector2D(2.2f/reach,2.2f/reach));
                for (float side : {-1.f,1.f}) {
                    program.setUniformValue("anchor",QVector2D(side*.89f,.04f));
                    gl->glDrawArrays(GL_TRIANGLES,28,144);
                }
            }
            }
            gl->glDisable(GL_CULL_FACE);
            gl->glDisable(GL_BLEND);
            if (textured) {
                gl->glBindTexture(GL_TEXTURE_2D,previousTexture);
                gl->glActiveTexture(previousUnit);
            }
            program.release();
        }
        painter.endNativePainting();
        return bound;
    }
};
}
