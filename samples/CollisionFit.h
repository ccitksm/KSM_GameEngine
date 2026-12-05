#ifndef GAME_COLLISION_FIT_H
#define GAME_COLLISION_FIT_H

#include <vector>

#include "box2d-lite/MathUtils.h"
#include "Image.h"

// img의 알파 채널(>=alphaThreshold인 픽셀)로부터 볼록껍질을 구하고 maxVerts 이하로 단순화해서
// 이미지 중심을 원점으로, +Y가 위로 가도록, 세로 길이가 targetWorldHeight가 되도록 스케일한 로컬 좌표로 반환한다.
// outWorldSize에는 변환 후 이미지 전체의 가로/세로 크기(스프라이트 렌더링 크기 참고용)가 담긴다.
bool BuildConvexHullFromAlpha(const ImageData& img, int alphaThreshold, int maxVerts,
	float targetWorldHeight, std::vector<Vec2>& outVerts, Vec2& outWorldSize);

#endif
