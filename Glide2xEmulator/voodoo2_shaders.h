#pragma once

#include <string>

inline const char* const rgShaderBlock1 = R"EOSHL1(

cbuffer Planes : register(b0)
{
	float4 g_pW;
	float4 g_pZ;
	float4 g_pR;
	float4 g_pG;
	float4 g_pB;
	float4 g_pA;
	float4 g_pS0;
	float4 g_pT0;
	float4 g_pS1;
	float4 g_pT1;
	float4 g_pBias;
	float4 g_e0;
	float4 g_e1;
	float4 g_e2;
	float4 g_misc;
	int4 g_corners01;
	int4 g_corner2;
};

cbuffer BoardState : register(b1)
{
	float4 g_f[63];
};

Texture2D<float4> g_tex[2] : register(t0);

RWTexture2D<uint4>  g_rgb0 : register(u0);
RWTexture2D<uint4>  g_rgb1 : register(u1);
RWTexture2D<float>  g_depth : register(u2);
RWTexture2D<float>  g_aux : register(u3);

RWBuffer<uint>      g_counters : register(u4);

#define CI_PIXELSIN		0
#define CI_CHROMAFAIL	1
#define CI_ZFAIL		2
#define CI_AFAIL		3
#define CI_PIXELSOUT	4

SamplerState g_point : register(s0);

#define G_FOGCOLOR		0
#define G_COLOR0		1
#define G_COLOR1		2
#define G_MODES			3
#define G_MASKS			4
#define G_TEST			5
#define G_BLEND			6
#define G_CCRGB			7
#define G_CCALPHA		8
#define G_CCBITS		9
#define G_CCADD			10
#define G_MISC			11
#define G_FOGBLEND		12
#define G_FOGDELTA		28
#define G_TMU0			44
#define G_TMU1			52
#define G_TEXBASE		60
#define G_EXTRA			61
#define G_RENDER		62

#define SG(g, c)			(g_f[(g)][(c)])
#define SGI(g, c)			((int) (SG((g), (c)) + 0.5))

struct Planes
{
	float4 pW : TEXCOORD0;
	float4 pZ : TEXCOORD1;
	float4 pR : TEXCOORD2;
	float4 pG : TEXCOORD3;
	float4 pB : TEXCOORD4;
	float4 pA : TEXCOORD5;
	float4 pS0 : TEXCOORD6;
	float4 pT0 : TEXCOORD7;
	float4 pS1 : TEXCOORD8;
	float4 pT1 : TEXCOORD9;
	float4 pBias : TEXCOORD10;
	float4 e0 : TEXCOORD11;
	float4 e1 : TEXCOORD12;
	float4 e2 : TEXCOORD13;
	float4 misc : TEXCOORD14;
};

float PlaneValue(float4 p, float2 xy)
{
	return p.x + p.y * xy.x + p.z * xy.y;
}

int TexAddress(float v, int iMax, int fClamp)
{
	int iv = (int) floor(v);
	if (fClamp)
		return clamp(iv, 0, iMax);
	return iv & iMax;
}

int Expand5(int v5) { return (v5 << 3) | (v5 >> 2); }
int Expand6(int v6) { return (v6 << 2) | (v6 >> 4); }

int DitherValue(int x, int y)
{
	int a = x & 1, b = y & 1;
	int c = (x >> 1) & 1, d = (y >> 1) & 1;
	if (SGI(G_MODES, 0) == 2)
		return 2 + 12 * b + a * (8 - 16 * b);
	return ((2 * a + 3 * b) & 3) * 4 + ((2 * c + 3 * d) & 3);
}

int DitherTo5(int v, int d, int fSubtract)
{
	if (!fSubtract)
		return v >> 3;
	return (((v << 1) - (v >> 4) + (v >> 7) + d) >> 1) >> 3;
}

int DitherTo6(int v, int d, int fSubtract)
{
	if (!fSubtract)
		return v >> 2;
	return (((v << 2) - (v >> 4) + (v >> 6) + d) >> 2) >> 2;
}

int Clamp8(float v)
{
	if (v <= 0.0) return 0;
	if (v >= 255.0) return 255;
	return (int) (v + 0.5);
}

int Clamp16(int v)
{
	if (v < 0) return 0;
	if (v > 65535) return 65535;
	return v;
}

int WFloat(float oow)
{
	if (oow >= 1.0) return 0;
	if (oow <= 0.0) return 0xffff;
	int k = (int) (ceil(-log2(oow)) - 1.0);
	if (k < 0) k = 0;
	if (k > 15) k = 15;
	float t = oow * exp2((float) (k + 1));
	if (t > 2.0) t = 2.0;
	return min(4096 * k + (int) floor(4096.0 * (2.0 - t)), 0xffff);
}

int DepthTest(int func, int v, int za)
{
	int r = 1;
	if (func == 0) r = 0;
	else if (func == 1) r = (v < za) ? 1 : 0;
	else if (func == 2) r = (v == za) ? 1 : 0;
	else if (func == 3) r = (v <= za) ? 1 : 0;
	else if (func == 4) r = (v > za) ? 1 : 0;
	else if (func == 5) r = (v != za) ? 1 : 0;
	else if (func == 6) r = (v >= za) ? 1 : 0;
	return r;
}

int AlphaTestRun(int func, int a, int ref)
{
	int r = 1;
	if (func == 0) r = 0;
	else if (func == 1) r = (a < ref) ? 1 : 0;
	else if (func == 2) r = (a == ref) ? 1 : 0;
	else if (func == 3) r = (a <= ref) ? 1 : 0;
	else if (func == 4) r = (a > ref) ? 1 : 0;
	else if (func == 5) r = (a != ref) ? 1 : 0;
	else if (func == 6) r = (a >= ref) ? 1 : 0;
	return r;
}

float FactorValue(int factor, float local, float localAlpha, float otherAlpha, float detail, float lodfrac)
{
	int f = factor & 7;
	int inv = (factor >= 8) ? 1 : 0;

	float m = 0.0;
	if (f == 1) m = local / 255.0;
	else if (f == 2) m = otherAlpha / 255.0;
	else if (f == 3) m = localAlpha / 255.0;
	else if (f == 4) m = detail;
	else if (f == 5) m = lodfrac / 255.0;
	if (inv)
		m = 1.0 - m;
	return saturate(m);
}

int CombineUnit(int factor, int zeroOther, int subLocal, int addLocal, int invert,
	float local, float localAlpha, float other, float otherAlpha, float detail, float lodfrac)
{
	float m = FactorValue(factor, local, localAlpha, otherAlpha, detail, lodfrac);

	float v = zeroOther ? 0.0 : other;
	if (subLocal)
		v -= local;
	v = v * m;
	if (addLocal & 1)
		v += local;
	if (addLocal & 2)
		v += localAlpha;

	int r = (int) (v + 0.5);
	if (r < 0) r = 0;
	if (r > 255) r = 255;
	if (invert)
		r = 255 - r;
	return r;
}

int LocalTerm(int sel, int iter, int constant, int z8, int w8)
{
	if (sel == 0) return iter;
	if (sel == 1) return constant;
	if (sel == 2) return z8;
	return w8;
}

float BlendChannel(int f, float s, float sa, float d, float da, float prefog, int fDestTerm)
{
	float other = fDestTerm ? s : d;
	if (f == 0) return 0.0;
	if (f == 1) return sa / 255.0;
	if (f == 2) return other / 255.0;
	if (f == 3) return da / 255.0;
	if (f == 4) return 1.0;
	if (f == 5) return (255.0 - sa) / 255.0;
	if (f == 6) return (255.0 - other) / 255.0;
	if (f == 7) return (255.0 - da) / 255.0;
	if (f == 0xf)
		return fDestTerm ? prefog / 255.0 : min(sa, 255.0 - da) / 255.0;
	return 0.0;
}

)EOSHL1";

inline const char* const rgShaderBlock2 = R"EOSHL2(

float4 Texel(int unit, float2 uv, int iMip, int iWidth, int iHeight)
{
	float2 tTexel = float2((uv.x + 0.5) / (float) iWidth, (uv.y + 0.5) / (float) iHeight);
	return g_tex[unit].SampleLevel(g_point, tTexel, (float) iMip);
}

void TmuPixel(int unit, Planes pl, float2 p, float iterw, inout float3 cother, inout float ca, float px)
{
	int base = unit ? G_TMU1 : G_TMU0;
	if (SGI(base + 4, 3) == 0)
		return;

	float s = PlaneValue(unit ? pl.pS1 : pl.pS0, p) / iterw;
	float t = PlaneValue(unit ? pl.pT1 : pl.pT0, p) / iterw;
	float dsdx = ddx(s), dtdx = ddx(t);
	float dsdy = ddy(s), dtdy = ddy(t);
	int lodmin = (int) SG(base + 4, 0);
	int lodmax = (int) SG(base + 4, 1);
	int clampS = SGI(base, 0);
	int clampT = SGI(base, 1);

	if (SGI(base, 2) && iterw < 0.0)
		s = t = 0.0;

	float hs = SG(G_MISC, 1);
	float dx = dsdx * dsdx + dtdx * dtdx;
	float dy = dsdy * dsdy + dtdy * dtdy;
	int lod = (int) (128.0 * log2(max(max(dx, dy) * hs * hs, 1.0e-30f)) + SG(base + 3, 0));
	if (SGI(base + 2, 2))
	{
		int i = ((int) px) & 3;
		lod += (((i & 1) << 3) | (((i >> 1) & 1) << 1)) << 4;
	}
	lod = min(max(lod, lodmin), lodmax);

	int ilod = lod >> 8;
	int lodmask = SGI(base + 4, 2);
	int ilodtop = lodmax >> 8;
	if (ilod > 8) ilod = 8;
	if (((lodmask >> ilod) & 1) == 0)
		ilod++;
	if (ilod > ilodtop) ilod = ilodtop;
	if (ilod > 8) ilod = 8;
	int lodfrac = ((lod >> 6) & 3) << 6;

	int wmask = SGI(base + 5, 0);
	int hmask = SGI(base + 5, 1);
	int smax = wmask >> ilod;
	int tmax = hmask >> ilod;

	int ilodbase = SGI(G_TEXBASE, unit);
	int miptop = (int) SG(G_TEXBASE, 2 + unit);
	int imip = max(ilod - ilodbase, 0);
	if (imip > miptop)
		imip = miptop;
	int iwidth = smax + 1;
	int iheight = tmax + 1;

	float sf = s * exp2(-(float) ilod);
	float tf = t * exp2(-(float) ilod);
	int fPoint = (lod == lodmin) ? (SGI(base + 1, 1) == 0) : (SGI(base + 1, 0) == 0);

	float4 texel;

	if (fPoint)
	{
		texel = Texel(unit, float2((float) TexAddress(sf, smax, clampS), (float) TexAddress(tf, tmax, clampT)),
			imip, iwidth, iheight);
	}
	else
	{
		float u = sf - 0.5;
		float v = tf - 0.5;
		int uf = (int) floor((u - floor(u)) * 256.0) & 0xff;
		int vf = (int) floor((v - floor(v)) * 256.0) & 0xff;
		int u0 = TexAddress(floor(u), smax, clampS), u1 = TexAddress(floor(u) + 1.0, smax, clampS);
		int v0 = TexAddress(floor(v), tmax, clampT), v1 = TexAddress(floor(v) + 1.0, tmax, clampT);
		float4 t00 = Texel(unit, float2((float) u0, (float) v0), imip, iwidth, iheight);
		float4 t10 = Texel(unit, float2((float) u1, (float) v0), imip, iwidth, iheight);
		float4 t01 = Texel(unit, float2((float) u0, (float) v1), imip, iwidth, iheight);
		float4 t11 = Texel(unit, float2((float) u1, (float) v1), imip, iwidth, iheight);
		float4 a = t00 + (t10 - t00) * ((float) uf / 256.0);
		float4 b = t01 + (t11 - t01) * ((float) uf / 256.0);
		texel = a + (b - a) * ((float) vf / 256.0);
	}

	if (SGI(base + 2, 3))
	{
		int iStep = (lodmask == 0x1ff) ? 1 : 2;
		int ilod2 = min(ilod + iStep, ilodtop);
		int imip2 = max(ilod2 - ilodbase, 0);
		if (imip2 > miptop)
			imip2 = miptop;
		int iwidth2 = (wmask >> ilod2) + 1;
		int iheight2 = (hmask >> ilod2) + 1;
		float sf2 = s * exp2(-(float) ilod2);
		float tf2 = t * exp2(-(float) ilod2);
		float4 t2 = Texel(unit, float2((float) TexAddress(sf2, wmask >> ilod2, clampS),
			(float) TexAddress(tf2, hmask >> ilod2, clampT)), imip2, iwidth2, iheight2);
		texel = texel + (t2 - texel) * ((float) lodfrac / 256.0);
	}

	float detail = 0.0;
	if (SG(base + 3, 1) > (float) lod)
	{
		float d = (SG(base + 3, 1) - (float) lod) * exp2((float) SGI(base + 3, 2)) / 256.0;
		float cap = SG(base + 3, 3);
		if (d > cap) d = cap;
		detail = saturate(d / 255.0);
	}

	float lodfracf = (float) lodfrac;
	float localAlpha = texel.a * 255.0;

	int rf = CombineUnit(SGI(base + 1, 3), SGI(base + 7, 2), SGI(base + 6, 0), SGI(base + 6, 1),
		SGI(base + 7, 0), texel.r * 255.0, localAlpha, cother.x, ca, detail, lodfracf);
	int gf = CombineUnit(SGI(base + 1, 3), SGI(base + 7, 2), SGI(base + 6, 0), SGI(base + 6, 1),
		SGI(base + 7, 0), texel.g * 255.0, localAlpha, cother.y, ca, detail, lodfracf);
	int bf = CombineUnit(SGI(base + 1, 3), SGI(base + 7, 2), SGI(base + 6, 0), SGI(base + 6, 1),
		SGI(base + 7, 0), texel.b * 255.0, localAlpha, cother.z, ca, detail, lodfracf);
	int af = CombineUnit(SGI(base + 2, 1), SGI(base + 7, 3), SGI(base + 6, 2), SGI(base + 6, 3),
		SGI(base + 7, 1), localAlpha, localAlpha, ca, ca, detail, lodfracf);

	cother = float3((float) rf, (float) gf, (float) bf);
	ca = (float) af;
}

struct VSOut
{
	float4 pos : SV_Position;
	Planes pl;
};

VSOut VSMain(uint id : SV_VertexID)
{
	VSOut o;
	o.pos = float4((float) ((id & 1) << 2) - 1.0, (float) ((id & 2) << 1) - 1.0, 0.0, 1.0);
	o.pl.pW = g_pW;
	o.pl.pZ = g_pZ;
	o.pl.pR = g_pR;
	o.pl.pG = g_pG;
	o.pl.pB = g_pB;
	o.pl.pA = g_pA;
	o.pl.pS0 = g_pS0;
	o.pl.pT0 = g_pT0;
	o.pl.pS1 = g_pS1;
	o.pl.pT1 = g_pT1;
	o.pl.pBias = g_pBias;
	o.pl.e0 = g_e0;
	o.pl.e1 = g_e1;
	o.pl.e2 = g_e2;
	o.pl.misc = g_misc;
	return o;
}

struct PSIn
{
	float4 pos : SV_Position;
	Planes pl;
};

)EOSHL2";

inline const char* const rgShaderBlock3 = R"EOSHL3(

int ExactEdgeSide(int4 recCorners01, int4 recCorner2, int iWinding, int2 recCenter16, int iEdge)
{
	int2 recA = (iEdge == 0) ? int2(recCorners01.x, recCorners01.y)
		: ((iEdge == 1) ? int2(recCorners01.z, recCorners01.w) : int2(recCorner2.x, recCorner2.y));
	int2 recB = (iEdge == 0) ? int2(recCorners01.z, recCorners01.w)
		: ((iEdge == 1) ? int2(recCorner2.x, recCorner2.y) : int2(recCorners01.x, recCorners01.y));
	if (recCorner2.z != 0) {
		int2 recA4 = recA >> 2;
		int2 recB4 = recB >> 2;
		int2 recC4 = recCenter16 >> 2;
		int iCross = (recB4.x - recA4.x) * (recC4.y - recA4.y) - (recB4.y - recA4.y) * (recC4.x - recA4.x);
		return iCross * iWinding;
	}
	double dx = (double) (recB.x - recA.x);
	double dy = (double) (recB.y - recA.y);
	double dCross = dx * ((double) recCenter16.y - (double) recA.y) - dy * ((double) recCenter16.x - (double) recA.x);
	int iSign = (dCross > 0.0) ? 1 : ((dCross < 0.0) ? -1 : 0);
	return iSign * iWinding;
}

bool InsideEdge(float fPlane, float fTie, int iExactSide, float fWindow)
{
	if (abs(fPlane) > fWindow)
		return (fPlane > 0.0);
	if (iExactSide == 0)
		return (fTie != 0.0);
	return (iExactSide > 0);
}

bool EdgeAccepts(int iEdge, float fPlane, float fTie, int4 recCorners01, int4 recCorner2,
	int iWinding, int2 recCenter16, float fWindow)
{
	if (abs(fPlane) > fWindow)
		return (fPlane >= 0.0);
	return InsideEdge(fPlane, fTie,
		ExactEdgeSide(recCorners01, recCorner2, iWinding, recCenter16, iEdge), fWindow);
}

void PSMain(PSIn i)
{
	int x = (int) i.pos.x;
	int y = (int) i.pos.y;
	float2 p = (SGI(G_EXTRA, 3) == 1) ? float2(i.pos.x, (float) SGI(G_MISC, 3) - i.pos.y) : i.pos.xy;
	int yr = (int) p.y;
	int rt = SGI(G_RENDER, 0);
	int aa = SGI(G_RENDER, 1);

	float cov = 1.0;
	float e0 = PlaneValue(i.pl.e0, p);
	float e1 = PlaneValue(i.pl.e1, p);
	float e2 = PlaneValue(i.pl.e2, p);
	const float ciTieWindow = 1.0 / 128.0;
	int2 recCenter16 = int2((int) (16.0 * p.x), (int) (16.0 * p.y));
	int iWinding = (i.pl.misc.x < 0.0) ? -1 : 1;
	if (aa & 1) cov *= saturate(e0 + 0.5);
	else if (!EdgeAccepts(0, e0, i.pl.e0.w, g_corners01, g_corner2, iWinding, recCenter16, ciTieWindow)) return;
	if (aa & 2) cov *= saturate(e1 + 0.5);
	else if (!EdgeAccepts(1, e1, i.pl.e1.w, g_corners01, g_corner2, iWinding, recCenter16, ciTieWindow)) return;
	if (aa & 4) cov *= saturate(e2 + 0.5);
	else if (!EdgeAccepts(2, e2, i.pl.e2.w, g_corners01, g_corner2, iWinding, recCenter16, ciTieWindow)) return;
	cov = floor(cov * 8.0) / 8.0;
	if (cov <= 0.0)
		return;

	float iterOow = PlaneValue(i.pl.pW, p);
	float iterw = (iterOow != 0.0) ? iterOow : 1.0;
	float w = (iterOow != 0.0) ? (1.0 / iterOow) : 1.0e20f;

	InterlockedAdd(g_counters[CI_PIXELSIN], 1u);

	float iterz = PlaneValue(i.pl.pZ, p);

	int z16 = Clamp16((int) floor(iterz / 4096.0));
	int z8 = z16 >> 8;
	int w8 = Clamp8(w);
	int a8 = Clamp8(PlaneValue(i.pl.pA, p));
	int r8 = Clamp8(PlaneValue(i.pl.pR, p));
	int g8 = Clamp8(PlaneValue(i.pl.pG, p));
	int b8 = Clamp8(PlaneValue(i.pl.pB, p));

	int constantA = Clamp8(SG(G_COLOR0, 0));
	float3 constantRGB = float3(SG(G_COLOR0, 1), SG(G_COLOR0, 2), SG(G_COLOR0, 3));
	float3 fogRGB = float3(SG(G_FOGCOLOR, 1), SG(G_FOGCOLOR, 2), SG(G_FOGCOLOR, 3));

	int depthMode = SGI(G_MASKS, 2);
	int depthval = 0;
	if (depthMode != 0)
	{
		if (depthMode == 1 || depthMode == 3)
			depthval = z16;
		else
			depthval = Clamp16((int) floor(w));
		if (depthMode == 1 || depthMode == 2)
			depthval = Clamp16(depthval + (int) PlaneValue(i.pl.pBias, p));
	}
	int depthok = 1;
	if (depthMode != 0)
	{
		int za = (depthMode == 3 || depthMode == 4) ? SGI(G_EXTRA, 0) : (int) (g_depth[int2(x, y)] + 0.5);
		depthok = DepthTest(SGI(G_MASKS, 3), depthval, za);

		if (!depthok)
			InterlockedAdd(g_counters[CI_ZFAIL], 1u);
	}

	float3 cother = float3((float) r8, (float) g8, (float) b8);
	float ca = (float) a8;

	TmuPixel(1, i.pl, p, iterw, cother, ca, (float) x);
	TmuPixel(0, i.pl, p, iterw, cother, ca, (float) x);

	int iterAlpha = SGI(G_CCADD, 2);
	int localR = LocalTerm(SGI(G_CCRGB, 2), iterAlpha ? Clamp8((float) r8 * (float) a8 / 255.0) : r8,
		(int) constantRGB.x, z8, w8);
	int localG = LocalTerm(SGI(G_CCRGB, 2), iterAlpha ? Clamp8((float) g8 * (float) a8 / 255.0) : g8,
		(int) constantRGB.y, z8, w8);
	int localB = LocalTerm(SGI(G_CCRGB, 2), iterAlpha ? Clamp8((float) b8 * (float) a8 / 255.0) : b8,
		(int) constantRGB.z, z8, w8);
	float localA = (float) LocalTerm(SGI(G_CCALPHA, 2), a8, constantA, z8, w8);

	int otherRgb = SGI(G_EXTRA, 1);
	int otherAlpha = SGI(G_EXTRA, 2);

	float otherR = cother.x, otherG = cother.y, otherB = cother.z, otherA = ca;
	if (otherRgb == 0) {
		otherR = (float) (iterAlpha ? Clamp8((float) r8 * (float) a8 / 255.0) : r8);
		otherG = (float) (iterAlpha ? Clamp8((float) g8 * (float) a8 / 255.0) : g8);
		otherB = (float) (iterAlpha ? Clamp8((float) b8 * (float) a8 / 255.0) : b8);
	}
	else if (otherRgb == 2) {
		otherR = constantRGB.x;
		otherG = constantRGB.y;
		otherB = constantRGB.z;
	}
	if (otherAlpha == 0)
		otherA = (float) a8;
	else if (otherAlpha == 2)
		otherA = (float) constantA;

	int chromaok = 1;
	if (depthok && SGI(G_MODES, 2)
		&& (((int) (otherR + 0.5) << 16) | ((int) (otherG + 0.5) << 8) | (int) (otherB + 0.5))
			== SGI(G_MODES, 3))
	{
		InterlockedAdd(g_counters[CI_CHROMAFAIL], 1u);
		chromaok = 0;
	}

	int alphaok = depthok && chromaok;
	if (alphaok && !AlphaTestRun(SGI(G_TEST, 1), Clamp8(otherA), SGI(G_TEST, 2)))
	{
		InterlockedAdd(g_counters[CI_AFAIL], 1u);
		alphaok = 0;
	}


	int r = CombineUnit(SGI(G_CCRGB, 1), SGI(G_CCBITS, 0), SGI(G_CCBITS, 2), SGI(G_CCADD, 0),
		SGI(G_CCRGB, 3), (float) localR, localA, otherR, otherA, 0.0, 0.0);
	int g = CombineUnit(SGI(G_CCRGB, 1), SGI(G_CCBITS, 0), SGI(G_CCBITS, 2), SGI(G_CCADD, 0),
		SGI(G_CCRGB, 3), (float) localG, localA, otherG, otherA, 0.0, 0.0);
	int b = CombineUnit(SGI(G_CCRGB, 1), SGI(G_CCBITS, 0), SGI(G_CCBITS, 2), SGI(G_CCADD, 0),
		SGI(G_CCRGB, 3), (float) localB, localA, otherB, otherA, 0.0, 0.0);
	int a = CombineUnit(SGI(G_CCALPHA, 1), SGI(G_CCBITS, 1), SGI(G_CCBITS, 3), SGI(G_CCADD, 1),
		SGI(G_CCALPHA, 3), localA, localA, otherA, otherA, 0.0, 0.0);

)EOSHL3";

inline const char* const rgShaderBlock4 = R"EOSHL4(

	int prefogR = r, prefogG = g, prefogB = b;

	int fogMode = SGI(G_MODES, 1);
	if (fogMode & 1)
	{
		int fogadd = (fogMode >> 1) & 1;
		int fogmult = (fogMode >> 2) & 1;
		int fogalpha = (fogMode >> 3) & 3;
		int fogconst = (fogMode >> 5) & 1;

		if (fogconst)
		{
			r = Clamp8(fogRGB.x);
			g = Clamp8(fogRGB.y);
			b = Clamp8(fogRGB.z);
		}
		else
		{
			int fogblend = 0;
			if (fogalpha == 1) fogblend = a8;
			else if (fogalpha == 2) fogblend = z8;
			else if (fogalpha == 3) fogblend = w8;
			else
			{
				int wf = WFloat(iterOow);
				int zone = (wf >> 10) & 0x3f;
				int frac = (wf >> 2) & 0xff;
				int delta = SGI(G_FOGDELTA + (zone >> 2), zone & 3) & SGI(G_MISC, 0);
				int deltaval = (delta * frac) >> 6;
				if ((fogMode >> 6) & 1)
					deltaval += (DitherValue(x, yr) & 3) << 4;
				fogblend = SGI(G_FOGBLEND + (zone >> 2), zone & 3) + (deltaval >> 4);
			}
			fogblend = min(fogblend + 1, 256);
			float blendf = (float) fogblend / 256.0;
			float fr = (fogadd ? 0.0 : fogRGB.x) - (fogmult ? 0.0 : (float) r);
			float fg = (fogadd ? 0.0 : fogRGB.y) - (fogmult ? 0.0 : (float) g);
			float fb = (fogadd ? 0.0 : fogRGB.z) - (fogmult ? 0.0 : (float) b);
			if (fogmult)
			{
				r = Clamp8(fr);
				g = Clamp8(fg);
				b = Clamp8(fb);
			}
			else
			{
				r = Clamp8((float) r + fr * blendf);
				g = Clamp8((float) g + fg * blendf);
				b = Clamp8((float) b + fb * blendf);
			}
		}
	}

	int blendEn = (SGI(G_BLEND, 0) == 4 && SGI(G_BLEND, 1) == 0 && SGI(G_BLEND, 2) == 4 && SGI(G_BLEND, 3) == 0)
		? 0 : 1;
	if (blendEn)
	{
		uint4 dst = (rt == 0) ? g_rgb0[int2(x, y)] : g_rgb1[int2(x, y)];
		int dr8 = (int) dst.x;
		int dg8 = (int) dst.y;
		int db8 = (int) dst.z;
		int da = 255;
		if (SGI(G_TEST, 3))
			da = (int) (g_aux[int2(x, y)] + 0.5);

		int dsub = (SGI(G_MODES, 0) == 1) ? 1 : 0;
		if (dsub)
		{
			int d = DitherValue(x, yr);
			dr8 = ((dr8 << 1) + 15 - d) >> 1;
			dg8 = ((dg8 << 2) + 15 - d) >> 2;
			db8 = ((db8 << 1) + 15 - d) >> 1;
		}

		float sr = (float) r, sg = (float) g, sb = (float) b;
		float sa = (float) a;
		float3 fsrc = float3(
			BlendChannel(SGI(G_BLEND, 0), sr, sa, (float) dr8, (float) da, (float) prefogR, 0),
			BlendChannel(SGI(G_BLEND, 0), sg, sa, (float) dg8, (float) da, (float) prefogG, 0),
			BlendChannel(SGI(G_BLEND, 0), sb, sa, (float) db8, (float) da, (float) prefogB, 0));
		float3 fdst = float3(
			BlendChannel(SGI(G_BLEND, 1), sr, sa, (float) dr8, (float) da, (float) prefogR, 1),
			BlendChannel(SGI(G_BLEND, 1), sg, sa, (float) dg8, (float) da, (float) prefogG, 1),
			BlendChannel(SGI(G_BLEND, 1), sb, sa, (float) db8, (float) da, (float) prefogB, 1));
		r = Clamp8(sr * fsrc.x + (float) dr8 * fdst.x);
		g = Clamp8(sg * fsrc.y + (float) dg8 * fdst.y);
		b = Clamp8(sb * fsrc.z + (float) db8 * fdst.z);

		float fsa = BlendChannel(SGI(G_BLEND, 2), sa, sa, (float) da, (float) da, sa, 0);
		float fad = BlendChannel(SGI(G_BLEND, 3), sa, sa, (float) da, (float) da, sa, 1);
		a = Clamp8(sa * fsa + (float) da * fad);
	}

	int dsub = (SGI(G_MODES, 0) == 1) ? 1 : 0;
	int d = DitherValue(x, yr);
	int writeok = depthok && chromaok && alphaok;
	if (SGI(G_MASKS, 0) && writeok)
	{
		uint4 col = uint4((uint) Expand5(DitherTo5(r, d, dsub)), (uint) Expand6(DitherTo6(g, d, dsub)),
			(uint) Expand5(DitherTo5(b, d, dsub)), SGI(G_MASKS, 1) ? (uint) a : (uint) 0);
		if (rt == 0)
			g_rgb0[int2(x, y)] = col;
		else
			g_rgb1[int2(x, y)] = col;

		InterlockedAdd(g_counters[CI_PIXELSOUT], 1u);
	}
	if (writeok && SGI(G_TEST, 0) && depthMode != 0 && cov >= 1.0)
	{
		if (SGI(G_TEST, 3))
			g_aux[int2(x, y)] = (float) a;
		else
			g_depth[int2(x, y)] = (float) depthval;
	}
}

)EOSHL4";

inline const char* const rgShaderBlock5 = R"EOSHL5(

struct FillVertex
{
	float4 pos : SV_Position;
};

cbuffer FillState : register(b2)
{
	float4 g_fillColor;
	float4 g_fillFlags;
	float4 g_fillValue;
};

FillVertex FillVSMain(uint iVertexId : SV_VertexID)
{
	FillVertex recVertex;
	float2 rgCorner[3] = { float2(-1.0, -1.0), float2(3.0, -1.0), float2(-1.0, 3.0) };
	recVertex.pos = float4(rgCorner[iVertexId], 0.0, 1.0);
	return recVertex;
}

void FillPSMain(FillVertex recVertex)
{
	int2 recPixel = int2(int(recVertex.pos.x), int(recVertex.pos.y));

	if (g_fillFlags.x > 0.5)
	{
		uint4 recColor = uint4(uint(g_fillColor.x), uint(g_fillColor.y), uint(g_fillColor.z),
			(g_fillFlags.y > 0.5) ? uint(g_fillColor.w) : 0u);
		if (g_fillValue.x > 0.5)
			g_rgb1[recPixel] = recColor;
		else
			g_rgb0[recPixel] = recColor;
	}
	if (g_fillFlags.z > 0.5)
		g_aux[recPixel] = g_fillColor.w;
	if (g_fillFlags.w > 0.5)
		g_depth[recPixel] = g_fillValue.y;
}

)EOSHL5";

inline const std::string Voodoo2ShaderSource = std::string(rgShaderBlock1) + rgShaderBlock2
	+ rgShaderBlock3 + rgShaderBlock4 + rgShaderBlock5;
