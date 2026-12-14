#pragma once

#include <vector>

#include "glide.h"
#include "PerformanceTextures.h"
#include "PerformanceTimer.h"

enum SceneTextureStyle
{
	SceneTextureStyleBase = 0,
	SceneTextureStyleAlpha = 1,
	SceneTextureStyleTwoTmu = 2,
	SceneTextureStyleLightmap = 3
};

enum SceneGroupKind
{
	SceneGroupDecalOpaque = 0,
	SceneGroupDecalDither = 1,
	SceneGroupTextureAlpha = 2,
	SceneGroupIteratedAlpha = 3,
	SceneGroupConstantModulated = 4,
	SceneGroupAdditiveGlow = 5,
	SceneGroupTwoTmu = 6,
	SceneGroupChromaKey = 7,
	SceneGroupLightmap = 8,
	SceneGroupFoggedDecal = 9,
	SceneGroupKindCount = 10
};

enum SceneDrawLayer
{
	SceneLayerOpaqueWorld = 0,
	SceneLayerKeyedDecals = 1,
	SceneLayerAlphaSprites = 2,
	SceneLayerHazeSheets = 3,
	SceneLayerGlow = 4,
	SceneLayerTintBands = 5,
	SceneLayerCount = 6
};

enum SceneQuadKind
{
	QuadKindFloor = 0,
	QuadKindWall = 1,
	QuadKindCeiling = 2,
	QuadKindBillboard = 3,
	QuadKindCubeFace = 4,
	QuadKindGlow = 5,
	QuadKindTintBand = 6
};

struct SceneVector3
{
	float fX;
	float fY;
	float fZ;
};

struct SceneGroup
{
	const char* strName;
	const char* strBlendMode;
	int iKind;
	int iQuads;
	int iPasses;
	int iTextureStyle;
};

class PerformanceScene
{
public:
	PerformanceScene(int iTrianglesWanted, const PerformanceTextures& textures);

	void Prepare(PerformanceTimer& timer);

	void DrawFrame(int iFrame, PerformanceTimer& timer);

	void SetBoardState();

	int GroupCount() const;
	const SceneGroup& Group(int iGroup) const;
	int QuadCount() const;
	int TriangleCount() const;
	FxBool IsValid() const;

	void SetResolution(float fWidth, float fHeight);

	void SetWholePixelCorners(int fOn);

private:
	struct SceneQuad
	{
		int iKind;
		int iGroupKind;
		int iFace;
		float fSide;
		float fX;
		float fY;
		float fZ;
		float fStartZ;
		float fHalfU;
		float fHalfV;
		float fPhase;
		float fSpeed;
		float fAmplitude;
		int iTexture;
		int iLightTexture;
		int fVisible;
		float fViewDepth;
	};

	void UpdateMotion(int iFrame);

	SceneVector3 WorldToView(const SceneVector3& rgPoint) const;

	SceneVector3 RotateCube(const SceneVector3& rgOffset) const;

	void ProjectQuad(int iQuad, int iFrame);

	int TextureForQuad(int iQuad, const SceneGroup& group, int iFrame, int iPass) const;

	void SetGroupState(const SceneGroup& group);

	void SetQuadSource(const SceneGroup& group, int iQuad, int iPass, int iFrame);

	void SetCornerTextureCoordinates(int iQuad, int iTexture, GrChipID_t iChip);

	void DrawQuad(int iQuad);

	const PerformanceTextures& textures;
	std::vector<SceneGroup> groups;
	std::vector<SceneQuad> quads;
	std::vector<GrVertex> corners;
	std::vector<int> groupQuadBase;
	std::vector<std::vector<int>> rgLayerGroups;
	std::vector<int> drawOrder;

	float fCameraX;
	float fCameraY;
	float fCameraZ;
	SceneVector3 rgCameraForward;
	SceneVector3 rgCameraRight;
	SceneVector3 rgCameraUp;

	SceneVector3 rgCubeCenter;
	float fCubeYaw;
	float fCubePitch;
	float fCubeRoll;
	float fCubeHalfSize;

	float fWidth;
	float fHeight;
	float fFocalLength;
	int fWholePixelCorners;

	int iClearPhase;
	int iProjectionPhase;
	std::vector<int> statePhases;
	std::vector<int> sourcePhases;
	std::vector<int> drawPhases;
	int iTriangles;
	int iQuads;
	int fValid;
};
