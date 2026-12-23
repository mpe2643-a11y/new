#pragma once
#include <juce_graphics/juce_graphics.h>
#include <vector>

// A small software 3D renderer: procedural meshes, per-pixel "materials", z-buffer.
struct DevilPose { float open = 0, vowel = .5f, hum = 0, yaw = 0, pitch = 0, roll = 0, lids = 0, brow = 0, breathe = 0; };

class DevilRenderer
{
    struct V3 { float x, y, z; };
    static V3 add (V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    static V3 sub (V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    static V3 mul (V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
    static float dot (V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    static V3 norm (V3 a) { return mul (a, 1.f / std::sqrt (dot (a, a) + 1e-9f)); }
    static float g (float x, float y, float sx, float sy) { x /= sx; y /= sy; return std::exp (-(x * x + y * y)); }
    static float step (float a, float b, float x) { x = juce::jlimit (0.f, 1.f, (x - a) / (b - a)); return x * x * (3 - 2 * x); }

    static float noise (V3 p, float f)
    {
        p = mul (p, f);
        const int x = (int) std::floor (p.x), y = (int) std::floor (p.y), z = (int) std::floor (p.z);
        const float fx = p.x - x, fy = p.y - y, fz = p.z - z;
        auto h = [] (int a, int b, int c)
        { juce::uint32 n = (juce::uint32) a * 374761393u + (juce::uint32) b * 668265263u + (juce::uint32) c * 2246822519u;
          n = (n ^ (n >> 13)) * 1274126177u; return (float) ((n >> 8) & 1023) / 1023.f; };
        auto l = [] (float a, float b, float t) { return a + (b - a) * t; };
        return l (l (l (h (x, y, z), h (x + 1, y, z), fx), l (h (x, y + 1, z), h (x + 1, y + 1, z), fx), fy),
                  l (l (h (x, y, z + 1), h (x + 1, y, z + 1), fx), l (h (x, y + 1, z + 1), h (x + 1, y + 1, z + 1), fx), fy), fz);
    }

    enum Kind { head, skin, shirt, ear };
    struct Vert { V3 local, rest, n; float sx, sy, z; };
    static V3 mix (V3 a, V3 b, float t) { return add (a, mul (sub (b, a), juce::jlimit (0.f, 1.f, t))); }

    DevilPose pose;
    float mouthW = .2f, mouthH = 0;
    std::vector<float> depth;
    std::vector<Vert> verts;

    V3 material (Kind kind, V3 p, V3 r, float& gloss) const
    {
        const float grain = noise (r, 38.f) - .5f, blotch = noise (r, 7.f) - .5f;
        V3 c { 198, 142, 114 };
        c = add (c, { grain * 26 + blotch * 24, grain * 22 + blotch * 8, grain * 18 + blotch * 6 });
        gloss = .22f;
        if (kind == shirt)
        {
            gloss = .05f;
            const float weave = noise (r, 60.f) * 18 + noise (r, 5.f) * 12;
            return { 44 + weave, 40 + weave, 44 + weave };
        }
        if (kind != head) return c;

        const float ax = std::abs (p.x), front = step (.15f, .45f, r.z);
        // buzzcut
        const float line = .60f - .20f * step (.35f, .8f, std::abs (r.x)) - .9f * step (.25f, -.6f, r.z);
        const float hair = step (line - .05f, line + .07f, r.y + grain * .08f);
        c = mix (c, noise (r, 55.f) > .42f ? V3 { 48, 36, 30 } : V3 { 110, 82, 68 }, hair * .92f);
        // short scruffy beard and moustache
        const float jawline = step (-.27f, -.44f, r.y + std::abs (r.x) * -.18f) * step (-.05f, .25f, r.z);
        const float tache = g (r.x, r.y + .29f, .22f, .045f) * front;
        const float beard = juce::jmax (jawline, tache) * (noise (r, 46.f) > .42f ? .8f : .3f);
        c = mix (c, { 58, 42, 34 }, beard);
        c = mix (c, { 190, 100, 90 }, (g (ax - .46f, p.y + .12f, .2f, .16f) * .25f + g (p.x, p.y + .04f, .11f, .09f) * .3f) * front);

        if (front > 0 && p.z > 0)
        {
            // eyes
            const float ex = (ax - .29f) / .135f, ey = (p.y - .17f) / .072f, e = ex * ex + ey * ey;
            c = mix (c, { 120, 70, 62 }, g (ax - .29f, p.y - .16f, .17f, .11f) * .45f);
            if (e < 1.f)
            {
                gloss = .9f;
                const float open = 1.f - pose.lids;
                if (ey > -1.f + 2.f * open - .15f) return { 170, 112, 94 };
                c = mix ({ 218, 208, 200 }, { 170, 120, 110 }, e - .4f);
                const float ix = (ax - .285f) / .062f, iy = (p.y - .165f) / .062f, ir = ix * ix + iy * iy;
                if (ir < 1.f) c = ir < .22f ? V3 { 8, 6, 6 } : V3 { 92, 62, 36 };
            }
            else if (e < 1.5f) c = mix (c, { 70, 38, 30 }, .55f);
            // brows
            const float by = p.y - (.30f + pose.brow * .05f - (ax - .3f) * (ax - .3f) * .8f + (ax - .3f) * pose.brow * .25f);
            if (std::abs (by) < .028f + grain * .03f && ax > .12f && ax < .48f) c = mix (c, { 50, 34, 28 }, .85f);
            // nostrils
            c = mix (c, { 60, 28, 24 }, g (ax - .065f, p.y + .19f, .032f, .018f));
            // mouth
            const float mx = p.x / mouthW, my = (p.y - (-.38f - mouthH * .5f)) / (mouthH * .5f + .012f);
            const float m = mx * mx + my * my;
            if (m < 1.f && mouthH > .015f)
            {
                gloss = .3f;
                if (my > .52f && std::abs (mx) < .72f) return std::fmod (std::abs (p.x), .052f) < .007f ? V3 { 110, 96, 80 } : V3 { 205, 194, 160 };
                if (my < -.35f) return { 130 + grain * 20, 48, 52 };
                return { 34, 6, 8 };
            }
            const float lx = p.x / (mouthW + .045f), ly = (p.y - (-.38f - mouthH * .5f)) / (mouthH * .5f + .058f);
            if (lx * lx + ly * ly < 1.f) { c = { 164 + grain * 30, 86, 82 }; gloss = .4f; if (mouthH <= .015f && std::abs (p.y + .38f) < .011f) c = { 70, 30, 30 }; }
        }
        return c;
    }

    V3 shapeHead (V3 d) const
    {
        const float low = step (.1f, -.7f, d.y);
        V3 p { d.x * .80f * (1.f + .16f * low), d.y * 1.02f, d.z * .86f };
        const float f = step (0.f, .5f, d.z), ax = std::abs (p.x);
        p.z += f * (.20f * g (p.x, p.y + .10f, .085f, .12f) + .09f * g (p.x, p.y - .08f, .055f, .16f)
                    + .07f * g (ax - .1f, p.y + .14f, .06f, .05f)                 // nose
                    - .085f * g (ax - .29f, p.y - .17f, .15f, .1f)                // sockets
                    + .06f * g (ax - .28f, p.y - .32f, .24f, .06f)                // brow
                    + .06f * g (ax - .42f, p.y + .14f, .22f, .2f)                 // cheeks
                    + .07f * g (p.x, p.y + .74f, .2f, .13f));                     // chin
        p.z += .11f * g (p.x, p.y + .96f, .4f, .12f) * f;                         // double chin
        const float jaw = f * step (-.36f, -.41f, p.y) * std::exp (-ax * ax * 5.f);
        p.y -= mouthH * jaw;
        return p;
    }

    template <typename Shape>
    void mesh (juce::Image::BitmapData& out, Kind kind, int nu, int nv, Shape shape, bool turnsWithHead, V3 origin)
    {
        verts.assign ((size_t) (nu * nv), {});
        for (int j = 0; j < nv; ++j)
            for (int i = 0; i < nu; ++i)
            {
                const float lat = -1.5707f + 3.1415f * j / (nv - 1), lon = 6.28318f * i / (nu - 1);
                const V3 d { std::cos (lat) * std::sin (lon), std::sin (lat), std::cos (lat) * std::cos (lon) };
                auto& v = verts[(size_t) (j * nu + i)];
                v.rest = d; v.local = shape (d);
            }
        auto rotate = [&] (V3 p)
        {
            if (! turnsWithHead) return p;
            float c = std::cos (pose.yaw), s = std::sin (pose.yaw);
            p = { c * p.x + s * p.z, p.y, -s * p.x + c * p.z };
            c = std::cos (pose.pitch); s = std::sin (pose.pitch);
            p = { p.x, c * p.y + s * p.z, -s * p.y + c * p.z };
            c = std::cos (pose.roll); s = std::sin (pose.roll);
            return V3 { c * p.x - s * p.y, s * p.x + c * p.y, p.z };
        };
        for (int j = 0; j < nv; ++j)
            for (int i = 0; i < nu; ++i)
            {
                auto at = [&] (int a, int b) { return verts[(size_t) (juce::jlimit (0, nv - 1, b) * nu + (a + nu - 1) % (nu - 1))].local; };
                auto& v = verts[(size_t) (j * nu + i)];
                V3 n = norm ({ 0, v.rest.y, 0 });
                if (j > 0 && j < nv - 1)
                {
                    const V3 a = sub (at (i + 1, j), at (i - 1, j)), b = sub (at (i, j + 1), at (i, j - 1));
                    n = norm ({ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x });
                }
                v.n = rotate (n);
                const V3 w = add (rotate (v.local), origin);
                const float persp = 7.f / (7.f - w.z);
                v.sx = out.width * .5f + w.x * persp * out.height * .235f;
                v.sy = out.height * .40f - w.y * persp * out.height * .235f;
                v.z = w.z;
            }
        const V3 key = norm ({ -.55f, .6f, .65f }), fill = norm ({ .8f, .1f, .35f }), halfway = norm (add (key, { 0, 0, 1 }));
        auto tri = [&] (const Vert& a, const Vert& b, const Vert& c)
        {
            const float area = (b.sx - a.sx) * (c.sy - a.sy) - (c.sx - a.sx) * (b.sy - a.sy);
            if (area >= -1e-4f) return;   // back face
            const int x0 = juce::jmax (0, (int) std::floor (juce::jmin (a.sx, b.sx, c.sx))), x1 = juce::jmin (out.width - 1, (int) std::ceil (juce::jmax (a.sx, b.sx, c.sx)));
            const int y0 = juce::jmax (0, (int) std::floor (juce::jmin (a.sy, b.sy, c.sy))), y1 = juce::jmin (out.height - 1, (int) std::ceil (juce::jmax (a.sy, b.sy, c.sy)));
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x)
                {
                    const float wa = ((b.sx - x) * (c.sy - y) - (c.sx - x) * (b.sy - y)) / area;
                    const float wb = ((c.sx - x) * (a.sy - y) - (a.sx - x) * (c.sy - y)) / area;
                    const float wc = 1.f - wa - wb;
                    if (wa < -.001f || wb < -.001f || wc < -.001f) continue;
                    const float z = wa * a.z + wb * b.z + wc * c.z;
                    auto& d = depth[(size_t) (y * out.width + x)];
                    if (z <= d) continue;
                    d = z;
                    auto lerp = [&] (V3 p, V3 q, V3 r) { return add (add (mul (p, wa), mul (q, wb)), mul (r, wc)); };
                    float gloss = 0;
                    const V3 col = material (kind, lerp (a.local, b.local, c.local), lerp (a.rest, b.rest, c.rest), gloss);
                    const V3 n = norm (lerp (a.n, b.n, c.n));
                    const float light = .30f + .78f * juce::jmax (0.f, dot (n, key)) + .22f * juce::jmax (0.f, dot (n, fill));
                    float s = juce::jmax (0.f, dot (n, halfway)); s *= s; s *= s; s *= s; s *= s;
                    s *= gloss * 150.f;
                    auto ch = [&] (float v) { return (juce::uint8) juce::jlimit (0.f, 255.f, v * light + s); };
                    out.setPixelColour (x, y, juce::Colour (ch (col.x), ch (col.y), ch (col.z)));
                }
        };
        for (int j = 0; j < nv - 1; ++j)
            for (int i = 0; i < nu - 1; ++i)
            {
                const auto& a = verts[(size_t) (j * nu + i)]; const auto& b = verts[(size_t) (j * nu + i + 1)];
                const auto& c = verts[(size_t) ((j + 1) * nu + i)]; const auto& d = verts[(size_t) ((j + 1) * nu + i + 1)];
                tri (a, b, c); tri (b, d, c);
            }
    }

public:
    void render (juce::Image& image, const DevilPose& newPose)
    {
        pose = newPose;
        static const float W[5] = { .10f, .14f, .20f, .23f, .26f }, H[5] = { .15f, .23f, .33f, .19f, .10f };
        const float pos = juce::jlimit (0.f, 1.f, pose.vowel) * 4.f;
        const int i = juce::jmin (3, (int) pos);
        const float t = pos - i, open = pose.open * (1.f - pose.hum);
        mouthW = .2f + (W[i] + t * (W[i + 1] - W[i]) - .2f) * step (0.f, .2f, open);
        mouthH = (H[i] + t * (H[i + 1] - H[i])) * open;

        image.clear (image.getBounds());
        depth.assign ((size_t) (image.getWidth() * image.getHeight()), -1e9f);
        juce::Image::BitmapData out (image, juce::Image::BitmapData::readWrite);

        auto blob = [&] (Kind kind, V3 centre, V3 r, float lean = 0)
        {
            mesh (out, kind, 41, 29, [=] (V3 d) { V3 p { d.x * r.x, d.y * r.y, d.z * r.z }; p.x += p.y * lean; return p; }, false, centre);
        };
        const float b = pose.breathe;
        blob (shirt, { 0, -2.55f, -.35f }, { 1.72f + b, 1.45f, .98f + b });        // chest and belly
        for (float s : { -1.f, 1.f })
        {
            blob (shirt, { s * 1.35f, -1.85f, -.45f }, { .72f, .55f, .62f }, -s * .3f);
            blob (skin,  { s * 1.83f, -2.5f, -.4f }, { .38f, .8f, .4f }, -s * .2f);
        }
        blob (skin, { 0, -.98f, -.28f }, { .70f, .55f, .62f });                     // thick neck
        mesh (out, head, 121, 101, [this] (V3 d) { return shapeHead (d); }, true, { 0, 0, 0 });
        for (float s : { -1.f, 1.f })
            mesh (out, ear, 25, 19, [s] (V3 d) { return V3 { s * .83f + d.x * .09f, .05f + d.y * .22f, -.08f + d.z * .13f }; }, true, { 0, 0, 0 });
    }
};
