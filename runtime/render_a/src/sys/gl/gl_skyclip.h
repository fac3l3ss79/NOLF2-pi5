// Camera-space sky-portal clipping for the OpenGL compatibility renderer.
// Clip convex portal polygons before perspective division. This deliberately
// returns a conservative screen-space rectangle, not a per-pixel stencil.
#ifndef LT_GL_SKYCLIP_H
#define LT_GL_SKYCLIP_H
#include <vector>
#include <cmath>
#include <cstddef>

struct GLSkyVertex { float x, y, z; };
struct GLSkyBounds {
    bool visible;
    float left, right, bottom, top;
    GLSkyBounds() : visible(false), left(1), right(-1), bottom(1), top(-1) {}
    void Full() { visible=true; left=bottom=-1; right=top=1; }
    void Add(float x, float y) {
        if (x < -1) x=-1; else if (x > 1) x=1;
        if (y < -1) y=-1; else if (y > 1) y=1;
        if (x < left) left=x;
        if (x > right) right=x;
        if (y < bottom) bottom=y;
        if (y > top) top=y;
        visible=true;
    }
    bool IsFull() const { return visible && left<=-1 && right>=1 && bottom<=-1 && top>=1; }
};

inline float GLSkyClipDistance(const GLSkyVertex &v, int plane, float tanX, float tanY)
{
    switch (plane) {
    // A very small positive near plane keeps adjacent openings conservative.
    case 0: return v.z - 0.01f;
    case 1: return v.x + v.z*tanX;
    case 2: return v.z*tanX - v.x;
    case 3: return v.y + v.z*tanY;
    default: return v.z*tanY - v.y;
    }
}

inline void GLSkyClipPortal(std::vector<GLSkyVertex> &poly,
                            std::vector<GLSkyVertex> &scratch,
                            float tanX, float tanY, GLSkyBounds &bounds)
{
    if (poly.size() < 3 || bounds.IsFull()) return;
    if (!(tanX>0) || !(tanY>0) || !std::isfinite(tanX) || !std::isfinite(tanY)) {
        bounds.Full(); return;
    }
    for (std::size_t i=0; i<poly.size(); ++i)
        if (!std::isfinite(poly[i].x) || !std::isfinite(poly[i].y) || !std::isfinite(poly[i].z)) {
            bounds.Full(); return; // corrupt metadata must not remove sky
        }
    for (int plane=0; plane<5 && !poly.empty(); ++plane) {
        scratch.clear();
        GLSkyVertex prev=poly.back();
        float dPrev=GLSkyClipDistance(prev,plane,tanX,tanY);
        for (std::size_t i=0; i<poly.size(); ++i) {
            GLSkyVertex next=poly[i];
            float dNext=GLSkyClipDistance(next,plane,tanX,tanY);
            if (!std::isfinite(dPrev) || !std::isfinite(dNext)) { bounds.Full(); return; }
            bool inPrev=dPrev>=0, inNext=dNext>=0;
            if (inPrev != inNext) {
                float t=dPrev/(dPrev-dNext);
                GLSkyVertex hit={prev.x+(next.x-prev.x)*t,
                                 prev.y+(next.y-prev.y)*t,
                                 prev.z+(next.z-prev.z)*t};
                scratch.push_back(hit);
            }
            if (inNext) scratch.push_back(next);
            prev=next; dPrev=dNext;
        }
        poly.swap(scratch);
    }
    for (std::size_t i=0; i<poly.size(); ++i) {
        const GLSkyVertex &v=poly[i];
        if (!(v.z>0)) { bounds.Full(); return; }
        float x=v.x/(v.z*tanX), y=v.y/(v.z*tanY);
        if (!std::isfinite(x) || !std::isfinite(y)) { bounds.Full(); return; }
        bounds.Add(x,y);
    }
}
#endif
