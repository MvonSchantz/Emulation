
#include "PerformanceScene.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "glideutl.h"

namespace
{
	const struct
	{
		int iKind;
		const char* strName;
		const char* strBlendMode;
		int iWeight;
		int iPasses;
		int iTextureStyle;
		int iLayer;
		int iQuadKind;
	}
	rgGroupTable[SceneGroupKindCount] = {
		{ SceneGroupDecalOpaque, "decal-opaque", "ONE/ZERO, texture decal",
			25, 1, SceneTextureStyleBase, SceneLayerOpaqueWorld, QuadKindFloor },
		{ SceneGroupDecalDither, "decal-dither", "ONE/ZERO, dithered 4x4, bilinear, mip dither",
			20, 1, SceneTextureStyleBase, SceneLayerOpaqueWorld, QuadKindWall },
		{ SceneGroupTwoTmu, "two-tmu-multiply", "ONE/ZERO, texture on both units, second unit multiplying",
			30, 1, SceneTextureStyleTwoTmu, SceneLayerOpaqueWorld, QuadKindCubeFace },
		{ SceneGroupLightmap, "lightmap-passes", "ONE/ZERO base pass, DST_COLOR/ZERO lightmap pass",
			10, 2, SceneTextureStyleLightmap, SceneLayerOpaqueWorld, QuadKindCeiling },
		{ SceneGroupChromaKey, "chromakey-masked", "ONE/ZERO, chroma key masking out the black bands",
			25, 1, SceneTextureStyleBase, SceneLayerKeyedDecals, QuadKindWall },
		{ SceneGroupTextureAlpha, "texture-alpha", "SRC_ALPHA/ONE_MINUS_SRC_ALPHA, texture alpha, alpha test",
			30, 1, SceneTextureStyleAlpha, SceneLayerAlphaSprites, QuadKindBillboard },
		{ SceneGroupIteratedAlpha, "iterated-alpha", "SRC_ALPHA/ONE_MINUS_SRC_ALPHA, iterated alpha, texture passed through",
			25, 1, SceneTextureStyleAlpha, SceneLayerHazeSheets, QuadKindBillboard },
		{ SceneGroupAdditiveGlow, "additive-glow", "ONE/ONE, iterated color times texture, added",
			25, 1, SceneTextureStyleBase, SceneLayerGlow, QuadKindGlow },
		{ SceneGroupConstantModulated, "constant-modulated", "SRC_ALPHA/ONE, constant color times texture",
			20, 1, SceneTextureStyleBase, SceneLayerTintBands, QuadKindTintBand },
		{ SceneGroupFoggedDecal, "fogged-decal", "ONE/ZERO, texture decal, fogged with the table",
			30, 1, SceneTextureStyleBase, SceneLayerOpaqueWorld, QuadKindFloor }
	};
	const int cifWeightTotal = 250;

	const float cifCorridorLength = 30.0f;
	const float cifCorridorHalfWidth = 6.0f;
	const float cifCorridorFloorY = -2.40f;
	const float cifCorridorCeilingY = 2.40f;
	const float cifNearWrap = 0.90f;
	const float cifNearClip = 0.60f;
	const float cifFocalLengthOverHeight = 1.15f;
	const float cifDepthFullScale = 65535.0f;

	const float cifCameraSpeed = 0.085f;
	const float cifStrafeAmplitude = 2.10f;
	const float cifStrafeSpeed = 0.021f;
	const float cifBobAmplitude = 0.55f;
	const float cifBobSpeed = 0.037f;
	const float cifYawAmplitude = 0.17f;
	const float cifYawSpeed = 0.013f;
	const float cifPitchAmplitude = 0.09f;
	const float cifPitchSpeed = 0.019f;

	const float cifCubeDistance = 24.0f;
	const float cifCubeSwing = 2.40f;
	const float cifCubeSwingSpeed = 0.017f;
	const float cifCubeBobAmplitude = 0.90f;
	const float cifCubeBobSpeed = 0.029f;
	const float cifCubeHalfSize = 3.10f;
	const float cifCubeYawSpeed = 0.023f;
	const float cifCubePitchSpeed = 0.017f;
	const float cifCubeRollSpeed = 0.011f;
	const int cifCubeTilesPerFace = 4;

	const float cifSpriteSwayAmplitude = 1.30f;
	const float cifSpriteSwaySpeed = 0.031f;
	const float cifHazeHalfWidth = 6.60f;
	const float cifHazeHalfHeight = 3.10f;
	const float cifGlowSwing = 1.05f;
	const float cifGlowSwingStep = 0.45f;
	const float cifGlowSpeed = 0.041f;
	const float cifTwoPi = 6.2831853f;

	const float cifTintDistance = 2.60f;
	const float cifTintWidthOverView = 1.10f;
	const float cifTintHeightOverBand = 1.05f;

	const int cifFloorLanes = 4;
	const int cifWallLanes = 2;

	const float afCornerRed[4] = { 255.0f, 64.0f, 64.0f, 255.0f };
	const float afCornerGreen[4] = { 64.0f, 255.0f, 64.0f, 255.0f };
	const float afCornerBlue[4] = { 64.0f, 64.0f, 255.0f, 255.0f };
	const float afCornerAlpha[4] = { 255.0f, 190.0f, 120.0f, 40.0f };

	const float cifGlowIteratedOverWhole = 0.35f;
	const float cifHazeAlphaOverFade = 0.30f;
	const float cifTintAlphaOverWhole = 0.30f;
	const float cifTintColorOverWhole = 0.34f;

	const GrColor_t cifClearColor = 0x00102030u;
	const GrColor_t cifFogColor = 0x00302820u;
	const float cifFogClearDepth = 6.0f;
	const float cifFogFoggedDepth = 26.0f;
	const float cifDepthFadeFar = 30.0f;
	const float cifDepthFadeNear = 10.0f;

	const SceneVector3 rgCubeFaces[6][3] = {
		{ {  1.0f,  0.0f,  0.0f }, {  0.0f,  0.0f,  1.0f }, {  0.0f,  1.0f,  0.0f } },
		{ { -1.0f,  0.0f,  0.0f }, {  0.0f,  0.0f,  1.0f }, {  0.0f,  1.0f,  0.0f } },
		{ {  0.0f,  1.0f,  0.0f }, {  1.0f,  0.0f,  0.0f }, {  0.0f,  0.0f,  1.0f } },
		{ {  0.0f, -1.0f,  0.0f }, {  1.0f,  0.0f,  0.0f }, {  0.0f,  0.0f,  1.0f } },
		{ {  0.0f,  0.0f,  1.0f }, {  1.0f,  0.0f,  0.0f }, {  0.0f,  1.0f,  0.0f } },
		{ {  0.0f,  0.0f, -1.0f }, {  1.0f,  0.0f,  0.0f }, {  0.0f,  1.0f,  0.0f } }
	};

	GrFog_t rgFogTable[GR_FOG_TABLE_SIZE];

	float ClampWhole(float fValue)
	{
		if (fValue < 0.0f)
		{
			return 0.0f;
		}
		if (fValue > 255.0f)
		{
			return 255.0f;
		}
		return fValue;
	}

	float DepthFade(float fViewDepth)
	{
		float fFade = (fViewDepth - cifDepthFadeNear) / (cifDepthFadeFar - cifDepthFadeNear);
		if (fFade < 0.0f)
		{
			fFade = 0.0f;
		}
		if (fFade > 1.0f)
		{
			fFade = 1.0f;
		}
		return 1.0f - fFade;
	}
}

PerformanceScene::PerformanceScene(int iTrianglesWanted, const PerformanceTextures& texturesSet)
	: textures(texturesSet)
{
	fWidth = 640.0f;
	fHeight = 480.0f;
	fFocalLength = fHeight * cifFocalLengthOverHeight;
	fWholePixelCorners = 0;
	fValid = 0;
	iTriangles = 0;
	iQuads = 0;
	iClearPhase = -1;
	iProjectionPhase = -1;
	fCameraX = 0.0f;
	fCameraY = 0.0f;
	fCameraZ = 0.0f;
	rgCameraForward.fX = 0.0f;
	rgCameraForward.fY = 0.0f;
	rgCameraForward.fZ = 1.0f;
	rgCameraRight.fX = 1.0f;
	rgCameraRight.fY = 0.0f;
	rgCameraRight.fZ = 0.0f;
	rgCameraUp.fX = 0.0f;
	rgCameraUp.fY = 1.0f;
	rgCameraUp.fZ = 0.0f;
	rgCubeCenter.fX = 0.0f;
	rgCubeCenter.fY = 0.0f;
	rgCubeCenter.fZ = cifCubeDistance;
	fCubeYaw = 0.0f;
	fCubePitch = 0.0f;
	fCubeRoll = 0.0f;
	fCubeHalfSize = cifCubeHalfSize;

	if ((iTrianglesWanted < 2 * SceneGroupKindCount) || ((iTrianglesWanted & 1) != 0))
	{
		return;
	}

	int iQuadsWanted = iTrianglesWanted / 2;

	int iAssigned = 0;
	for (int iGroup = 0; iGroup < SceneGroupKindCount; iGroup++)
	{
		SceneGroup group;
		group.strName = rgGroupTable[iGroup].strName;
		group.strBlendMode = rgGroupTable[iGroup].strBlendMode;
		group.iKind = rgGroupTable[iGroup].iKind;
		group.iPasses = rgGroupTable[iGroup].iPasses;
		group.iTextureStyle = rgGroupTable[iGroup].iTextureStyle;
		group.iQuads = (int) (((long long) rgGroupTable[iGroup].iWeight * (long long) iQuadsWanted)
			/ (long long) cifWeightTotal);
		if (group.iQuads < 1)
		{
			group.iQuads = 1;
		}
		groups.push_back(group);
		iAssigned += group.iQuads * group.iPasses;
	}

	int iRest = iQuadsWanted - iAssigned;
	if (iRest > 0)
	{
		groups[0].iQuads += iRest / groups[0].iPasses;
	}
	else if (iRest < 0)
	{
		int iFirstWeight = rgGroupTable[0].iPasses;
		groups[0].iQuads -= (-iRest + iFirstWeight - 1) / iFirstWeight;
		if (groups[0].iQuads < 1)
		{
			groups[0].iQuads = 1;
		}
	}

	for (int iGroup = 0; iGroup < (int) groups.size(); iGroup++)
	{
		iQuads += groups[iGroup].iQuads;
		iTriangles += 2 * groups[iGroup].iQuads * groups[iGroup].iPasses;
	}

	if ((iQuads <= 0) || (textures.Count() <= 0))
	{
		iQuads = 0;
		groups.clear();
		return;
	}

	groupQuadBase.clear();
	for (int iGroup = 0; iGroup < (int) groups.size(); iGroup++)
	{
		const SceneGroup& group = groups[iGroup];
		int iQuadKind = rgGroupTable[iGroup].iQuadKind;
		groupQuadBase.push_back((int) quads.size());

		for (int iQuad = 0; iQuad < group.iQuads; iQuad++)
		{
			SceneQuad quad;
			quad.iKind = iQuadKind;
			quad.iGroupKind = rgGroupTable[iGroup].iKind;
			quad.iFace = iQuad % (6 * cifCubeTilesPerFace);
			quad.fPhase = (float) ((iQuad * 7) % 13) * 0.48f + (float) iGroup * 0.7f;
			quad.fSpeed = 0.012f + 0.006f * (float) ((iQuad * 5) % 4);
			quad.fAmplitude = 0.40f + 0.30f * (float) ((iQuad * 3) % 3);
			quad.iTexture = iQuad + iGroup * 3;
			quad.iLightTexture = iQuad + iGroup * 5 + 7;
			quad.fVisible = 0;
			quad.fViewDepth = cifCorridorLength;

			float fSpreadLength = cifCorridorLength - 2.0f * cifNearWrap;
			float fFraction = (float) iQuad / (float) group.iQuads;
			float fStartZ = cifNearWrap + fFraction * fSpreadLength;
			int iLane = iQuad % cifFloorLanes;
			int iRows = (group.iQuads + cifFloorLanes - 1) / cifFloorLanes;
			float fRowDepth = fSpreadLength / (float) iRows;
			quad.fSide = ((iQuad & 1) != 0) ? 1.0f : -1.0f;
			quad.fStartZ = fStartZ;
			quad.fZ = fStartZ;

			if (iQuadKind == QuadKindFloor)
			{
				quad.fStartZ = cifNearWrap + (float) (iQuad / cifFloorLanes) * fRowDepth;
				quad.fZ = quad.fStartZ;
				quad.fX = -cifCorridorHalfWidth + (float) (2 * iLane + 1) * cifCorridorHalfWidth / (float) cifFloorLanes;
				quad.fY = cifCorridorFloorY;
				quad.fHalfU = cifCorridorHalfWidth / (float) cifFloorLanes;
				quad.fHalfV = fRowDepth * 0.5f;
			}
			else if (iQuadKind == QuadKindCeiling)
			{
				quad.fStartZ = cifNearWrap + (float) (iQuad / cifFloorLanes) * fRowDepth;
				quad.fZ = quad.fStartZ;
				quad.fX = -cifCorridorHalfWidth + (float) (2 * iLane + 1) * cifCorridorHalfWidth / (float) cifFloorLanes;
				quad.fY = cifCorridorCeilingY;
				quad.fHalfU = cifCorridorHalfWidth / (float) cifFloorLanes;
				quad.fHalfV = fRowDepth * 0.5f;
			}
			else if (iQuadKind == QuadKindWall)
			{
				int iSlot = iQuad % (2 * cifWallLanes);
				int iWallRows = (group.iQuads + 2 * cifWallLanes - 1) / (2 * cifWallLanes);
				float fPanelDepth = fSpreadLength / (float) iWallRows;
				quad.fStartZ = cifNearWrap + (float) (iQuad / (2 * cifWallLanes)) * fPanelDepth;
				quad.fZ = quad.fStartZ;
				quad.fSide = (iSlot < cifWallLanes) ? -1.0f : 1.0f;
				quad.fX = quad.fSide * cifCorridorHalfWidth;
				quad.fY = cifCorridorFloorY
					+ (float) (2 * (iSlot % cifWallLanes) + 1) * (cifCorridorCeilingY - cifCorridorFloorY) / (2.0f * (float) cifWallLanes);
				quad.fHalfU = fPanelDepth * 0.5f;
				quad.fHalfV = (cifCorridorCeilingY - cifCorridorFloorY) / (2.0f * (float) cifWallLanes);
			}
			else if (iQuadKind == QuadKindBillboard)
			{
				if (group.iKind == SceneGroupIteratedAlpha)
				{
					quad.fX = 0.0f;
					quad.fY = 0.0f;
					quad.fHalfU = cifHazeHalfWidth;
					quad.fHalfV = cifHazeHalfHeight;
				}
				else
				{
					quad.fX = -cifCorridorHalfWidth + 0.6f
						+ (2.0f * cifCorridorHalfWidth - 1.2f) * (float) ((iQuad * 3) % 7) / 6.0f;
					quad.fY = cifCorridorFloorY + 0.70f
						+ (cifCorridorCeilingY - cifCorridorFloorY - 1.40f) * (float) ((iQuad * 4) % 5) / 4.0f;
					quad.fHalfU = 0.50f + 0.60f * (float) ((iQuad * 2) % 4);
					quad.fHalfV = 0.50f + 0.60f * (float) ((iQuad * 3) % 3);
					quad.fAmplitude = cifSpriteSwayAmplitude;
					quad.fSpeed = cifSpriteSwaySpeed + 0.004f * (float) (iQuad % 4);
				}
			}
			else if (iQuadKind == QuadKindGlow)
			{
				quad.fX = 0.0f;
				quad.fY = 0.0f;
				quad.fZ = fCameraZ + cifCubeDistance;
				quad.fHalfU = 0.75f + 0.55f * (float) ((iQuad * 2) % 4);
				quad.fHalfV = 0.75f + 0.55f * (float) ((iQuad * 4) % 3);
				quad.fPhase = cifTwoPi * (float) iQuad / (float) group.iQuads;
				quad.fAmplitude = cifCubeHalfSize * (cifGlowSwing + cifGlowSwingStep * (float) (iQuad % 3));
				quad.fSpeed = cifGlowSpeed + 0.004f * (float) (iQuad % 3);
			}
			else if (iQuadKind == QuadKindCubeFace)
			{
				quad.fX = 0.0f;
				quad.fY = 0.0f;
				quad.fZ = fCameraZ + cifCubeDistance;
				quad.fHalfU = cifCubeHalfSize / 2.0f;
				quad.fHalfV = cifCubeHalfSize / 2.0f;
			}
			else
			{
				quad.fX = 0.0f;
				quad.fY = 0.0f;
				quad.fZ = cifTintDistance;
				quad.fHalfU = 1.0f;
				quad.fHalfV = 1.0f;
				quad.fPhase = fFraction;
				quad.fAmplitude = (float) group.iQuads;
			}

			quads.push_back(quad);
		}
	}

	rgLayerGroups.clear();
	for (int iLayer = 0; iLayer < SceneLayerCount; iLayer++)
	{
		std::vector<int> layerGroups;
		for (int iGroup = 0; iGroup < (int) groups.size(); iGroup++)
		{
			if (rgGroupTable[iGroup].iLayer == iLayer)
			{
				layerGroups.push_back(iGroup);
			}
		}
		rgLayerGroups.push_back(layerGroups);
	}

	corners.assign((size_t) iQuads * 4u, GrVertex());
	for (size_t i = 0; i < corners.size(); i++)
	{
		for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++)
		{
			corners[i].tmuvtx[iUnit].sow = 0.0f;
			corners[i].tmuvtx[iUnit].tow = 0.0f;
			corners[i].tmuvtx[iUnit].oow = 1.0f;
		}
	}

	fValid = 1;
}

void PerformanceScene::Prepare(PerformanceTimer& timer)
{
	iClearPhase = timer.AddPhase("buffer clear");
	iProjectionPhase = timer.AddPhase("vertex projection");

	statePhases.clear();
	sourcePhases.clear();
	drawPhases.clear();
	for (int iGroup = 0; iGroup < (int) groups.size(); iGroup++)
	{
		std::string strPhase = std::string("state:") + groups[iGroup].strName;
		statePhases.push_back(timer.AddPhase(strPhase.c_str()));
		strPhase = std::string("source:") + groups[iGroup].strName;
		sourcePhases.push_back(timer.AddPhase(strPhase.c_str()));
		strPhase = std::string("draw:") + groups[iGroup].strName;
		drawPhases.push_back(timer.AddPhase(strPhase.c_str()));
	}
}

void PerformanceScene::SetBoardState()
{
	grGammaCorrectionValue(1.0f);
	grDepthBufferMode(GR_DEPTHBUFFER_ZBUFFER);
	grDepthBufferFunction(GR_CMP_GREATER);
	grDepthMask(FXTRUE);
	grDepthBiasLevel(0);
	grCullMode(GR_CULL_DISABLE);
	grColorMask(FXTRUE, FXTRUE);
	grChromakeyMode(GR_CHROMAKEY_DISABLE);
	grChromakeyValue(0x00000000u);
	grDitherMode(GR_DITHER_DISABLE);
	grFogMode(GR_FOG_DISABLE);
	grFogColorValue(cifFogColor);

	guFogGenerateLinear(rgFogTable, cifFogClearDepth, cifFogFoggedDepth);
	grFogTable(rgFogTable);
	grAlphaTestFunction(GR_CMP_ALWAYS);
	grAlphaTestReferenceValue(0);
	grConstantColorValue(0x00ffffffu);
	grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ZERO, GR_BLEND_ZERO);
	grTexClampMode(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
	grTexClampMode(GR_TMU1, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
	grTexMipMapMode(GR_TMU0, GR_MIPMAP_NEAREST, FXFALSE);
	grTexMipMapMode(GR_TMU1, GR_MIPMAP_NEAREST, FXFALSE);
	grTexFilterMode(GR_TMU0, GR_TEXTUREFILTER_POINT_SAMPLED, GR_TEXTUREFILTER_POINT_SAMPLED);
	grTexFilterMode(GR_TMU1, GR_TEXTUREFILTER_POINT_SAMPLED, GR_TEXTUREFILTER_POINT_SAMPLED);
	grTexDetailControl(GR_TMU0, 2, 112, 1.0f);
	grTexDetailControl(GR_TMU1, 2, 112, 1.0f);
	grTexLodBiasValue(GR_TMU0, 0.0f);
	grTexLodBiasValue(GR_TMU1, 0.0f);

	grResetTriStats();
	grSstResetPerfStats();
}

void PerformanceScene::SetResolution(float fNewWidth, float fNewHeight)
{
	if ((fNewWidth > 0.0f) && (fNewHeight > 0.0f))
	{
		fWidth = fNewWidth;
		fHeight = fNewHeight;
		fFocalLength = fHeight * cifFocalLengthOverHeight;
	}
}

void PerformanceScene::SetWholePixelCorners(int fOn)
{
	fWholePixelCorners = fOn;
}

void PerformanceScene::DrawFrame(int iFrame, PerformanceTimer& timer)
{
	if (!fValid)
	{
		return;
	}

	timer.Start(iClearPhase);
	grBufferClear(cifClearColor, 0, GR_ZDEPTHVALUE_FARTHEST);
	timer.Stop(iClearPhase);

	UpdateMotion(iFrame);

	timer.Start(iProjectionPhase);
	for (int iQuad = 0; iQuad < iQuads; iQuad++)
	{
		ProjectQuad(iQuad, iFrame);
	}
	timer.Stop(iProjectionPhase);

	for (int iLayer = 0; iLayer < SceneLayerCount; iLayer++)
	{
		const std::vector<int>& layerGroups = rgLayerGroups[(size_t) iLayer];
		for (size_t iEntry = 0; iEntry < layerGroups.size(); iEntry++)
		{
			int iGroup = layerGroups[iEntry];
			const SceneGroup& group = groups[(size_t) iGroup];

			timer.Start(statePhases[(size_t) iGroup]);
			SetGroupState(group);
			timer.Stop(statePhases[(size_t) iGroup]);

			int iBase = groupQuadBase[(size_t) iGroup];
			drawOrder.clear();
			for (int iQuad = 0; iQuad < group.iQuads; iQuad++)
			{
				drawOrder.push_back(iBase + iQuad);
			}
			if (iLayer != SceneLayerOpaqueWorld)
			{
				std::sort(drawOrder.begin(), drawOrder.end(), [this](int iLeft, int iRight)
				{
					return quads[(size_t) iLeft].fViewDepth > quads[(size_t) iRight].fViewDepth;
				});
			}

			timer.Start(drawPhases[(size_t) iGroup]);
			for (int iPass = 0; iPass < group.iPasses; iPass++)
			{
				for (size_t iQuad = 0; iQuad < drawOrder.size(); iQuad++)
				{
					int iQuadNumber = drawOrder[iQuad];
					if (!quads[(size_t) iQuadNumber].fVisible)
					{
						continue;
					}

					timer.Start(sourcePhases[(size_t) iGroup]);
					SetQuadSource(group, iQuadNumber, iPass, iFrame);
					timer.Stop(sourcePhases[(size_t) iGroup]);

					DrawQuad(iQuadNumber);
				}
			}
			timer.Stop(drawPhases[(size_t) iGroup]);
		}
	}
}

void PerformanceScene::UpdateMotion(int iFrame)
{
	float fFrame = (float) iFrame;

	fCameraX = cifStrafeAmplitude * sinf(fFrame * cifStrafeSpeed);
	fCameraY = cifBobAmplitude * sinf(fFrame * cifBobSpeed);
	float fYaw = cifYawAmplitude * sinf(fFrame * cifYawSpeed);
	float fPitch = cifPitchAmplitude * sinf(fFrame * cifPitchSpeed);
	fCameraZ += cifCameraSpeed;

	float fYawCos = cosf(fYaw);
	float fYawSin = sinf(fYaw);
	float fPitchCos = cosf(fPitch);
	float fPitchSin = sinf(fPitch);
	rgCameraForward.fX = fYawSin * fPitchCos;
	rgCameraForward.fY = fPitchSin;
	rgCameraForward.fZ = fYawCos * fPitchCos;
	rgCameraRight.fX = fYawCos;
	rgCameraRight.fY = 0.0f;
	rgCameraRight.fZ = -fYawSin;
	rgCameraUp.fX = -fYawSin * fPitchSin;
	rgCameraUp.fY = fPitchCos;
	rgCameraUp.fZ = -fYawCos * fPitchSin;

	fCubeYaw += cifCubeYawSpeed;
	fCubePitch += cifCubePitchSpeed;
	fCubeRoll += cifCubeRollSpeed;
	rgCubeCenter.fX = fCameraX + cifCubeSwing * sinf(fFrame * cifCubeSwingSpeed);
	rgCubeCenter.fY = fCameraY + cifCubeBobAmplitude * sinf(fFrame * cifCubeBobSpeed);
	rgCubeCenter.fZ = fCameraZ + cifCubeDistance;

	for (int iQuad = 0; iQuad < iQuads; iQuad++)
	{
		SceneQuad& quad = quads[(size_t) iQuad];
		float fSway = quad.fAmplitude * sinf(quad.fPhase + fFrame * quad.fSpeed);

		if (quad.iKind == QuadKindCubeFace)
		{
			quad.fX = rgCubeCenter.fX;
			quad.fY = rgCubeCenter.fY;
			quad.fZ = rgCubeCenter.fZ;
			continue;
		}

		if (quad.iKind == QuadKindTintBand)
		{
			float fViewHalfHeight = (fHeight * 0.5f) * cifTintDistance / fFocalLength;
			float fViewHalfWidth = (fWidth * 0.5f) * cifTintDistance / fFocalLength;
			float fBandHeight = 2.0f * fViewHalfHeight * cifTintHeightOverBand / quad.fAmplitude;
			float fSlide = cifTintDistance * 0.35f * sinf(fFrame * 0.02f);
			quad.fHalfU = fViewHalfWidth * cifTintWidthOverView;
			quad.fHalfV = fBandHeight * 0.5f;
			float fBandY = -fViewHalfHeight + (quad.fPhase + 0.5f) * 2.0f * fViewHalfHeight
				+ fViewHalfHeight * 0.10f * sinf(fFrame * 0.03f);
			quad.fX = fCameraX + rgCameraForward.fX * cifTintDistance
				+ rgCameraRight.fX * fSlide + rgCameraUp.fX * fBandY;
			quad.fY = fCameraY + rgCameraForward.fY * cifTintDistance
				+ rgCameraRight.fY * fSlide + rgCameraUp.fY * fBandY;
			quad.fZ = fCameraZ + rgCameraForward.fZ * cifTintDistance
				+ rgCameraRight.fZ * fSlide + rgCameraUp.fZ * fBandY;
			continue;
		}

		if (quad.iKind == QuadKindGlow)
		{
			float fAngle = quad.fPhase + fFrame * quad.fSpeed;
			quad.fX = rgCubeCenter.fX + quad.fAmplitude * cosf(fAngle);
			quad.fY = rgCubeCenter.fY + 0.70f * quad.fAmplitude * sinf(fAngle);
			quad.fZ = rgCubeCenter.fZ;
			continue;
		}

		quad.fStartZ -= cifCameraSpeed;
		if (quad.fStartZ < cifNearWrap)
		{
			quad.fStartZ += cifCorridorLength;
		}
		quad.fZ = fCameraZ + quad.fStartZ;

		if (quad.iKind == QuadKindBillboard)
		{
			if (quad.fHalfU >= cifHazeHalfWidth)
			{
				quad.fX = fCameraX * 0.35f + fSway * 0.30f;
				quad.fY = 0.0f;
			}
			else
			{
				quad.fX = -cifCorridorHalfWidth + 0.6f
					+ (2.0f * cifCorridorHalfWidth - 1.2f) * (float) ((iQuad * 3) % 7) / 6.0f
					+ fSway * 0.35f;
				quad.fY = cifCorridorFloorY + 0.70f
					+ (cifCorridorCeilingY - cifCorridorFloorY - 1.40f) * (float) ((iQuad * 4) % 5) / 4.0f
					+ 0.25f * fSway;
			}
		}
	}
}

SceneVector3 PerformanceScene::WorldToView(const SceneVector3& rgPoint) const
{
	SceneVector3 rgDelta;
	rgDelta.fX = rgPoint.fX - fCameraX;
	rgDelta.fY = rgPoint.fY - fCameraY;
	rgDelta.fZ = rgPoint.fZ - fCameraZ;

	SceneVector3 rgView;
	rgView.fX = rgDelta.fX * rgCameraRight.fX + rgDelta.fY * rgCameraRight.fY + rgDelta.fZ * rgCameraRight.fZ;
	rgView.fY = rgDelta.fX * rgCameraUp.fX + rgDelta.fY * rgCameraUp.fY + rgDelta.fZ * rgCameraUp.fZ;
	rgView.fZ = rgDelta.fX * rgCameraForward.fX + rgDelta.fY * rgCameraForward.fY + rgDelta.fZ * rgCameraForward.fZ;
	return rgView;
}

SceneVector3 PerformanceScene::RotateCube(const SceneVector3& rgOffset) const
{
	float fYawCos = cosf(fCubeYaw);
	float fYawSin = sinf(fCubeYaw);
	float fPitchCos = cosf(fCubePitch);
	float fPitchSin = sinf(fCubePitch);
	float fRollCos = cosf(fCubeRoll);
	float fRollSin = sinf(fCubeRoll);

	SceneVector3 rgRolled;
	rgRolled.fX = rgOffset.fX * fRollCos + rgOffset.fY * fRollSin;
	rgRolled.fY = -rgOffset.fX * fRollSin + rgOffset.fY * fRollCos;
	rgRolled.fZ = rgOffset.fZ;

	SceneVector3 rgPitched;
	rgPitched.fX = rgRolled.fX;
	rgPitched.fY = rgRolled.fY * fPitchCos - rgRolled.fZ * fPitchSin;
	rgPitched.fZ = rgRolled.fY * fPitchSin + rgRolled.fZ * fPitchCos;

	SceneVector3 rgTurned;
	rgTurned.fX = rgPitched.fX * fYawCos + rgPitched.fZ * fYawSin;
	rgTurned.fY = rgPitched.fY;
	rgTurned.fZ = -rgPitched.fX * fYawSin + rgPitched.fZ * fYawCos;
	return rgTurned;
}

void PerformanceScene::ProjectQuad(int iQuad, int iFrame)
{
	SceneQuad& quad = quads[(size_t) iQuad];
	GrVertex* ptrCorners = &corners[(size_t) iQuad * 4u];

	SceneVector3 rgCenter;
	rgCenter.fX = quad.fX;
	rgCenter.fY = quad.fY;
	rgCenter.fZ = quad.fZ;

	SceneVector3 rgAxisU;
	SceneVector3 rgAxisV;
	SceneVector3 rgNormal;
	rgNormal.fX = 0.0f;
	rgNormal.fY = 0.0f;
	rgNormal.fZ = 0.0f;
	float fCornerU[4];
	float fCornerV[4];

	if (quad.iKind == QuadKindCubeFace)
	{
		int iFace = quad.iFace / cifCubeTilesPerFace;
		int iTile = quad.iFace % cifCubeTilesPerFace;
		const SceneVector3* ptrFace = rgCubeFaces[iFace];
		rgNormal = RotateCube(ptrFace[0]);
		rgAxisU = RotateCube(ptrFace[1]);
		rgAxisV = RotateCube(ptrFace[2]);

		float fTileU = ((iTile & 1) != 0) ? quad.fHalfU : -quad.fHalfU;
		float fTileV = ((iTile >> 1) != 0) ? quad.fHalfV : -quad.fHalfV;
		SceneVector3 rgFaceNormal = RotateCube(ptrFace[0]);
		SceneVector3 rgFaceU = RotateCube(ptrFace[1]);
		SceneVector3 rgFaceV = RotateCube(ptrFace[2]);
		rgCenter.fX = rgCubeCenter.fX + fCubeHalfSize * rgFaceNormal.fX + fTileU * rgFaceU.fX + fTileV * rgFaceV.fX;
		rgCenter.fY = rgCubeCenter.fY + fCubeHalfSize * rgFaceNormal.fY + fTileU * rgFaceU.fY + fTileV * rgFaceV.fY;
		rgCenter.fZ = rgCubeCenter.fZ + fCubeHalfSize * rgFaceNormal.fZ + fTileU * rgFaceU.fZ + fTileV * rgFaceV.fZ;
	}
	else if (quad.iKind == QuadKindFloor)
	{
		rgAxisU.fX = 1.0f;
		rgAxisU.fY = 0.0f;
		rgAxisU.fZ = 0.0f;
		rgAxisV.fX = 0.0f;
		rgAxisV.fY = 0.0f;
		rgAxisV.fZ = 1.0f;
		rgNormal.fY = 1.0f;
	}
	else if (quad.iKind == QuadKindCeiling)
	{
		rgAxisU.fX = 1.0f;
		rgAxisU.fY = 0.0f;
		rgAxisU.fZ = 0.0f;
		rgAxisV.fX = 0.0f;
		rgAxisV.fY = 0.0f;
		rgAxisV.fZ = 1.0f;
		rgNormal.fY = -1.0f;
	}
	else if (quad.iKind == QuadKindWall)
	{
		rgAxisU.fX = 0.0f;
		rgAxisU.fY = 0.0f;
		rgAxisU.fZ = 1.0f;
		rgAxisV.fX = 0.0f;
		rgAxisV.fY = 1.0f;
		rgAxisV.fZ = 0.0f;
		rgNormal.fX = -quad.fSide;
	}
	else
	{
		rgAxisU = rgCameraRight;
		rgAxisV = rgCameraUp;
		rgNormal.fX = -rgCameraForward.fX;
		rgNormal.fY = -rgCameraForward.fY;
		rgNormal.fZ = -rgCameraForward.fZ;
	}

	for (int iCorner = 0; iCorner < 4; iCorner++)
	{
		fCornerU[iCorner] = ((iCorner & 1) != 0) ? quad.fHalfU : -quad.fHalfU;
		fCornerV[iCorner] = ((iCorner & 2) != 0) ? quad.fHalfV : -quad.fHalfV;

		SceneVector3 rgPoint;
		rgPoint.fX = rgCenter.fX + rgAxisU.fX * fCornerU[iCorner] + rgAxisV.fX * fCornerV[iCorner];
		rgPoint.fY = rgCenter.fY + rgAxisU.fY * fCornerU[iCorner] + rgAxisV.fY * fCornerV[iCorner];
		rgPoint.fZ = rgCenter.fZ + rgAxisU.fZ * fCornerU[iCorner] + rgAxisV.fZ * fCornerV[iCorner];

		SceneVector3 rgView = WorldToView(rgPoint);
		float fDepth = rgView.fZ;
		if (fDepth < cifNearClip)
		{
			fDepth = cifNearClip;
		}

		float fProjection = fFocalLength / fDepth;
		ptrCorners[iCorner].x = fWidth * 0.5f + rgView.fX * fProjection;
		ptrCorners[iCorner].y = fHeight * 0.5f - rgView.fY * fProjection;
		if (fWholePixelCorners != 0)
		{
			ptrCorners[iCorner].x = floorf(ptrCorners[iCorner].x);
			ptrCorners[iCorner].y = floorf(ptrCorners[iCorner].y);
		}
		ptrCorners[iCorner].z = fDepth;
		ptrCorners[iCorner].oow = 1.0f / fDepth;
		ptrCorners[iCorner].ooz = cifDepthFullScale / fDepth;

		if (quad.iGroupKind == SceneGroupIteratedAlpha)
		{
			ptrCorners[iCorner].r = (float) ((cifFogColor >> 16) & 0xffu);
			ptrCorners[iCorner].g = (float) ((cifFogColor >> 8) & 0xffu);
			ptrCorners[iCorner].b = (float) (cifFogColor & 0xffu);
			ptrCorners[iCorner].a = ClampWhole(cifHazeAlphaOverFade * 255.0f * DepthFade(fDepth));
		}
		else if (quad.iKind == QuadKindBillboard || quad.iKind == QuadKindTintBand)
		{
			float fFade = 255.0f * DepthFade(fDepth);
			ptrCorners[iCorner].r = ClampWhole(255.0f - 40.0f * (float) (iCorner & 1));
			ptrCorners[iCorner].g = ClampWhole(210.0f - 60.0f * (float) ((iCorner >> 1) & 1));
			ptrCorners[iCorner].b = ClampWhole(150.0f + 60.0f * (float) ((iCorner >> 2) & 1));
			ptrCorners[iCorner].a = ClampWhole(fFade);
		}
		else if (quad.iKind == QuadKindGlow)
		{
			ptrCorners[iCorner].r = ClampWhole(cifGlowIteratedOverWhole * afCornerRed[iCorner]);
			ptrCorners[iCorner].g = ClampWhole(cifGlowIteratedOverWhole * afCornerGreen[iCorner]);
			ptrCorners[iCorner].b = ClampWhole(cifGlowIteratedOverWhole * afCornerBlue[iCorner]);
			ptrCorners[iCorner].a = ClampWhole(cifGlowIteratedOverWhole * afCornerAlpha[iCorner]);
		}
		else
		{
			ptrCorners[iCorner].r = afCornerRed[iCorner];
			ptrCorners[iCorner].g = afCornerGreen[iCorner];
			ptrCorners[iCorner].b = afCornerBlue[iCorner];
			ptrCorners[iCorner].a = afCornerAlpha[iCorner];
		}
	}

	SceneVector3 rgViewCenter = WorldToView(rgCenter);
	quad.fViewDepth = rgViewCenter.fZ;

	quad.fVisible = 0;
	if (rgViewCenter.fZ > cifNearClip)
	{
		float fFacing = (rgCenter.fX - fCameraX) * rgNormal.fX
			+ (rgCenter.fY - fCameraY) * rgNormal.fY
			+ (rgCenter.fZ - fCameraZ) * rgNormal.fZ;
		if (fFacing < 0.0f)
		{
			float fLowestX = ptrCorners[0].x;
			float fHighestX = ptrCorners[0].x;
			float fLowestY = ptrCorners[0].y;
			float fHighestY = ptrCorners[0].y;
			for (int iCorner = 1; iCorner < 4; iCorner++)
			{
				fLowestX = (ptrCorners[iCorner].x < fLowestX) ? ptrCorners[iCorner].x : fLowestX;
				fHighestX = (ptrCorners[iCorner].x > fHighestX) ? ptrCorners[iCorner].x : fHighestX;
				fLowestY = (ptrCorners[iCorner].y < fLowestY) ? ptrCorners[iCorner].y : fLowestY;
				fHighestY = (ptrCorners[iCorner].y > fHighestY) ? ptrCorners[iCorner].y : fHighestY;
			}

			if ((fHighestX > -64.0f) && (fLowestX < fWidth + 64.0f)
				&& (fHighestY > -64.0f) && (fLowestY < fHeight + 64.0f))
			{
				quad.fVisible = 1;
			}
		}
	}

	(void) iFrame;
}

int PerformanceScene::TextureForQuad(int iQuad, const SceneGroup& group, int iFrame, int iPass) const
{
	int iBaseCount = textures.BaseCount();
	int iAlphaCount = textures.AlphaCount();
	int iCycle = iFrame / 16;

	if (group.iTextureStyle == SceneTextureStyleAlpha)
	{
		if (iAlphaCount <= 0)
		{
			return 0;
		}
		int iAlpha = (quads[(size_t) iQuad].iTexture + iCycle) % iAlphaCount;
		return iBaseCount + iAlpha;
	}

	if (iBaseCount <= 0)
	{
		return 0;
	}

	if (group.iTextureStyle == SceneTextureStyleLightmap && iPass == 1)
	{
		return (quads[(size_t) iQuad].iLightTexture + iCycle) % iBaseCount;
	}

	return (quads[(size_t) iQuad].iTexture + iCycle) % iBaseCount;
}

void PerformanceScene::SetQuadSource(const SceneGroup& group, int iQuad, int iPass, int iFrame)
{
	int iTexture = TextureForQuad(iQuad, group, iFrame, iPass);
	GrTexInfo info = textures.Info(iTexture);
	grTexSource(GR_TMU0, textures.Address(iTexture), GR_MIPMAPLEVELMASK_BOTH, &info);
	SetCornerTextureCoordinates(iQuad, iTexture, GR_TMU0);

	if (group.iTextureStyle == SceneTextureStyleTwoTmu)
	{
		int iBaseCount = textures.BaseCount();
		int iAlphaCount = textures.AlphaCount();
		if (iAlphaCount > 0)
		{
			int iLight = iBaseCount + ((quads[(size_t) iQuad].iLightTexture + iFrame / 16) % iAlphaCount);
			GrTexInfo lightInfo = textures.Info(iLight);
			grTexSource(GR_TMU1, textures.Address(iLight), GR_MIPMAPLEVELMASK_BOTH, &lightInfo);
			SetCornerTextureCoordinates(iQuad, iLight, GR_TMU1);
		}
	}

	if (group.iTextureStyle == SceneTextureStyleLightmap)
	{
		if (iPass == 0)
		{
			grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE, GR_BLEND_ZERO);
			grDepthMask(FXTRUE);
		}
		else
		{
			grAlphaBlendFunction(GR_BLEND_DST_COLOR, GR_BLEND_ZERO, GR_BLEND_ZERO, GR_BLEND_ZERO);
			grDepthMask(FXFALSE);
		}
	}

	(void) iFrame;
}

void PerformanceScene::SetCornerTextureCoordinates(int iQuad, int iTexture, GrChipID_t iChip)
{
	int iSize = textures.SizeOf(iTexture);
	GrVertex* ptrCorners = &corners[(size_t) iQuad * 4u];

	for (int iCorner = 0; iCorner < 4; iCorner++)
	{
		GrVertex* ptrVertex = &ptrCorners[iCorner];
		float fUnitU = ((iCorner & 1) != 0) ? 1.0f : 0.0f;
		float fUnitV = ((iCorner & 2) != 0) ? 1.0f : 0.0f;

		ptrVertex->tmuvtx[iChip].sow = fUnitU * (float) (iSize - 1) * ptrVertex->oow;
		ptrVertex->tmuvtx[iChip].tow = fUnitV * (float) (iSize - 1) * ptrVertex->oow;
		ptrVertex->tmuvtx[iChip].oow = ptrVertex->oow;
	}
}

void PerformanceScene::DrawQuad(int iQuad)
{
	const GrVertex* ptrCorners = &corners[(size_t) iQuad * 4u];

	grDrawTriangle(&ptrCorners[0], &ptrCorners[1], &ptrCorners[2]);
	grDrawTriangle(&ptrCorners[1], &ptrCorners[3], &ptrCorners[2]);
}

void PerformanceScene::SetGroupState(const SceneGroup& group)
{
	grColorMask(FXTRUE, FXTRUE);
	grDepthBufferMode(GR_DEPTHBUFFER_ZBUFFER);
	grDepthBufferFunction(GR_CMP_GREATER);
	grDepthMask(FXTRUE);
	grDepthBiasLevel(0);
	grCullMode(GR_CULL_DISABLE);
	grChromakeyMode(GR_CHROMAKEY_DISABLE);
	grDitherMode(GR_DITHER_DISABLE);
	grFogMode(GR_FOG_DISABLE);
	grAlphaTestFunction(GR_CMP_ALWAYS);
	grAlphaTestReferenceValue(0);
	grTexClampMode(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
	grTexMipMapMode(GR_TMU0, GR_MIPMAP_NEAREST, FXFALSE);
	grTexFilterMode(GR_TMU0, GR_TEXTUREFILTER_POINT_SAMPLED, GR_TEXTUREFILTER_POINT_SAMPLED);
	grTexDetailControl(GR_TMU0, 2, 112, 1.0f);
	grTexLodBiasValue(GR_TMU0, 0.0f);

	FxU32 dwIdleAddress = textures.UsedBytes();
	GrTexInfo idleInfo = textures.Info(0);
	grTexSource(GR_TMU1, dwIdleAddress, GR_MIPMAPLEVELMASK_BOTH, &idleInfo);
	grTexClampMode(GR_TMU1, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
	grTexMipMapMode(GR_TMU1, GR_MIPMAP_NEAREST, FXFALSE);
	grTexFilterMode(GR_TMU1, GR_TEXTUREFILTER_POINT_SAMPLED, GR_TEXTUREFILTER_POINT_SAMPLED);
	grTexCombine(GR_TMU1, GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
		GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE, FXFALSE, FXFALSE);
	grTexCombineFunction(GR_TMU1, GR_TEXTURECOMBINE_DECAL);

	grTexCombine(GR_TMU0, GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
		GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE, FXFALSE, FXFALSE);
	grTexCombineFunction(GR_TMU0, GR_TEXTURECOMBINE_DECAL);

	int iKind = group.iKind;

	if (iKind == SceneGroupDecalOpaque)
	{
		grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_NONE, FXFALSE);
		grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ZERO, GR_BLEND_ZERO);
	}
	else if (iKind == SceneGroupDecalDither)
	{
		grDitherMode(GR_DITHER_4x4);
		grTexMipMapMode(GR_TMU0, GR_MIPMAP_NEAREST_DITHER, FXFALSE);
		grTexFilterMode(GR_TMU0, GR_TEXTUREFILTER_BILINEAR, GR_TEXTUREFILTER_BILINEAR);
		grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_NONE, FXFALSE);
		grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ZERO, GR_BLEND_ZERO);
	}
	else if (iKind == SceneGroupTextureAlpha)
	{
		grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaBlendFunction(GR_BLEND_SRC_ALPHA, GR_BLEND_ONE_MINUS_SRC_ALPHA, GR_BLEND_ZERO, GR_BLEND_ZERO);
		grAlphaTestFunction(GR_CMP_GREATER);
		grAlphaTestReferenceValue(60);
		grDepthMask(FXFALSE);
	}
	else if (iKind == SceneGroupIteratedAlpha)
	{
		grTexCombineFunction(GR_TMU0, GR_TEXTURECOMBINE_OTHER);
		grColorCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_NONE, FXFALSE);
		grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_NONE, FXFALSE);
		grAlphaBlendFunction(GR_BLEND_SRC_ALPHA, GR_BLEND_ONE_MINUS_SRC_ALPHA, GR_BLEND_SRC_ALPHA, GR_BLEND_ONE_MINUS_SRC_ALPHA);
		grDepthMask(FXFALSE);
	}
	else if (iKind == SceneGroupConstantModulated)
	{
		grConstantColorValue4(cifTintColorOverWhole, cifTintColorOverWhole * 0.40f,
			cifTintColorOverWhole * 0.55f, cifTintAlphaOverWhole);
		grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_LOCAL,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaBlendFunction(GR_BLEND_SRC_ALPHA, GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ZERO);
		grDepthMask(FXFALSE);
	}
	else if (iKind == SceneGroupAdditiveGlow)
	{
		grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_LOCAL,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_NONE, FXFALSE);
		grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ONE, GR_BLEND_ONE, GR_BLEND_ONE);
		grDepthMask(FXFALSE);
	}
	else if (iKind == SceneGroupTwoTmu)
	{
		grTexCombine(GR_TMU1, GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE, FXFALSE, FXFALSE);
		grTexCombineFunction(GR_TMU1, GR_TEXTURECOMBINE_MULTIPLY);
		grTexFilterMode(GR_TMU1, GR_TEXTUREFILTER_BILINEAR, GR_TEXTUREFILTER_BILINEAR);
		grTexDetailControl(GR_TMU1, 2, 112, 1.0f);
		grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ZERO, GR_BLEND_ZERO);
	}
	else if (iKind == SceneGroupChromaKey)
	{
		grChromakeyMode(GR_CHROMAKEY_ENABLE);
		grChromakeyValue(0x00000000u);
		grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_NONE, FXFALSE);
		grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ZERO, GR_BLEND_ZERO);
		grDepthMask(FXFALSE);
		grDepthBiasLevel(1);
	}
	else if (iKind == SceneGroupLightmap)
	{
		grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE, GR_BLEND_ZERO);
	}
	else if (iKind == SceneGroupFoggedDecal)
	{
		grFogMode(GR_FOG_WITH_TABLE);
		grFogColorValue(cifFogColor);
		grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_NONE, FXFALSE);
		grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ZERO, GR_BLEND_ZERO);
	}
}

int PerformanceScene::GroupCount() const
{
	return (int) groups.size();
}

const SceneGroup& PerformanceScene::Group(int iGroup) const
{
	return groups[(size_t) iGroup];
}

int PerformanceScene::QuadCount() const
{
	return iQuads;
}

int PerformanceScene::TriangleCount() const
{
	return iTriangles;
}

FxBool PerformanceScene::IsValid() const
{
	return (FxBool) fValid;
}
