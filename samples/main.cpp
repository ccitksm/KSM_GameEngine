/*
* Copyright (c) 2006-2007 Erin Catto http://www.gphysics.com
*
* Permission to use, copy, modify, distribute and sell this software
* and its documentation for any purpose is hereby granted without fee,
* provided that the above copyright notice appear in all copies.
* Erin Catto makes no representations about the suitability
* of this software for any purpose.
* It is provided "as is" without express or implied warranty.
*/

#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#include "imgui/imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl2.h"

#define GLFW_INCLUDE_NONE
#include "glad/glad.h"
#include "GLFW/glfw3.h"

#include "box2d-lite/World.h"
#include "box2d-lite/Body.h"
#include "box2d-lite/Joint.h"

#include "Game.h"
#include "Assets.h"
#include "Sound.h"

namespace
{
	GLFWwindow* mainWindow = NULL;

	Game game;

	float timeStep = 1.0f / 60.0f;

	int width = 1280;
	int height = 720;

	// 카메라: 탑이 높아질수록 줌아웃 + 위로 패닝, 매 프레임 목표값으로 부드럽게 보간
	const float kBaseZoom = 10.0f;
	const float kMaxZoom = 40.0f;
	const float kZoomPerHeight = 0.5f;
	const float kBasePanY = 8.0f;
	const float kPanPerHeight = 0.55f;
	const float kCameraLerpSpeed = 3.0f;

	float currentZoom = kBaseZoom;
	float currentPanY = kBasePanY;

	// 착지 충격에 따른 화면 흔들림
	const float kShakeImpulseScale = 0.5f;
	const float kShakeDecayPerSecond = 7.0f;
	float shakeMagnitude = 0.0f;

	// 이번 프레임 투영행렬의 월드 좌표 경계(마우스 좌표를 월드로 역변환할 때 사용)
	float projLeft = -1.0f, projRight = 1.0f, projBottom = -1.0f, projTop = 1.0f;

	bool showCollisionDebug = false;	// G키로 토글 - 스프라이트 위에 실제 충돌 도형(와이어프레임)을 겹쳐 그려서 그림과 비교

	float gustEffectPhase = 0.0f;

	ImFont* casualFont = NULL;	// 조작키 안내 등 HUD용 - 캐쥬얼한 느낌을 위해 툴팁용 기본 폰트보다 크고 굵게 별도 로드
}

static void glfwErrorCallback(int error, const char* description)
{
	printf("GLFW error %d: %s\n", error, description);
}

// 캐쥬얼한 느낌을 위해 기본값을 큼직한 굵은 한글 폰트(casualFont)로 - 색은 줄마다 다르게 줘서 더 발랄하게
static void DrawText(int x, int y, const char* string, ImVec4 color = ImVec4(1.0f, 0.75f, 0.55f, 1.0f), ImFont* font = casualFont)
{
	ImVec2 p;
	p.x = float(x);
	p.y = float(y);
	ImGui::Begin("Overlay", NULL, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar);
	ImGui::SetCursorPos(p);
	if (font)
		ImGui::PushFont(font);
	ImGui::TextColored(color, "%s", string);
	if (font)
		ImGui::PopFont();
	ImGui::End();
}

// 텍스처가 있으면 그 그림을, 없으면 종류별로 색이 다른 자리표시자 네모를 그려서 "글자가 아니라 비주얼"로 구분되게 함.
// 같은 종류가 대기열에 여러 번 나올 수 있어 ImGui ID 충돌을 막으려고 uniqueId로 PushID를 건다.
static void DrawCharacterKindIcon(CharacterKind kind, float size, int uniqueId)
{
	ImGui::PushID(uniqueId);

	const Texture& tex = Assets::GetCharacterTexture(kind);
	if (tex.valid)
	{
		ImGui::Image((ImTextureID)(intptr_t)tex.glId, ImVec2(size, size));
	}
	else
	{
		// 캐릭터 수가 계속 늘어나므로 고정 색상표 대신 종류 인덱스를 색상환에 뿌려서 자동으로 구분되는 색을 만든다.
		float hue = fmodf((float)kind * 0.61803398875f, 1.0f);	// 황금비 간격 - 인접 인덱스끼리도 색이 잘 겹치지 않음
		ImVec4 color = (ImVec4)ImColor::HSV(hue, 0.55f, 1.0f);

		char label[2] = { GetCharacterKindName(kind)[0], '\0' };
		ImGui::PushStyleColor(ImGuiCol_Button, color);
		ImGui::Button(label, ImVec2(size, size));
		ImGui::PopStyleColor();
	}

	ImGui::PopID();
}

// 화면 오른쪽 위에 "다음 블록" 대기열 미리보기 - Tetris류 next 박스처럼 조작키와 분리된 위치에 표시.
// 이름 글자 대신 실제 캐릭터 모양(이미지 있으면 이미지, 없으면 색 네모)으로 보여준다.
static void DrawQueuePanel(Game& game)
{
	ImGui::SetNextWindowPos(ImVec2((float)width - 10.0f, 10.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
	ImGui::Begin("QueueOverlay", NULL, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar);

	char header[32];
	sprintf(header, "Next (R: Reroll x%d)", game.GetRerollsLeft());
	ImGui::TextColored(ImColor(230, 153, 153, 255), "%s", header);

	// 대기열은 보여주기 전용(교체 불가) - 그냥 들어올 순서대로 미리보기만 나열
	for (int i = 0; i < game.GetQueuePreviewCount(); ++i)
		DrawCharacterKindIcon(game.GetQueuePreview(i), 32.0f, i);

	ImGui::End();
}

// 충돌 도형 디버그 선
static void DrawShape(const Shape& shape, const Vec2& pos, const Mat22& R)
{
	if (shape.type == Shape_Circle)
	{
		Vec2 center = pos + R * shape.centroid;
		const int kSegments = 16;
		glBegin(GL_LINE_LOOP);
		for (int i = 0; i < kSegments; ++i)
		{
			float theta = (2.0f * k_pi * i) / kSegments;
			Vec2 p = center + Vec2(shape.radius * cosf(theta), shape.radius * sinf(theta));
			glVertex2f(p.x, p.y);
		}
		glEnd();
	}
	else
	{
		glBegin(GL_LINE_LOOP);
		for (int i = 0; i < shape.vertexCount; ++i)
		{
			Vec2 p = pos + R * shape.vertices[i];
			glVertex2f(p.x, p.y);
		}
		glEnd();
	}
}

static void DrawBody(Body* body)
{
	Mat22 R(body->rotation);

	glColor3f(0.8f, 0.8f, 0.9f);

	for (int i = 0; i < body->shapeCount; ++i)
		DrawShape(body->shapes[i], body->position, R);
}

// body->width 크기의 텍스처 사각형을 그 자리에 그린다. squash는 렌더링 전용 비균등 스케일(통통 튕기는 연출)
// body->width(충돌 도형 bbox) 안에 텍스처 자신의 가로세로 비율을 유지한 채 "contain"으로 맞춰 그린다.
// 캐릭터마다 기본/충돌 이미지 해상도·비율이 다를 수 있어서, 그냥 body->width로 꽉 채우면 찌그러져 보임.
static Vec2 FitHalfSizeToTexture(const Vec2& bodyWidth, const Texture& tex)
{
	if (tex.width <= 0 || tex.height <= 0)
		return 0.5f * bodyWidth;

	float texAspect = (float)tex.width / (float)tex.height;
	float boxAspect = bodyWidth.x / bodyWidth.y;

	Vec2 size;
	if (texAspect > boxAspect)
	{
		size.x = bodyWidth.x;
		size.y = bodyWidth.x / texAspect;
	}
	else
	{
		size.y = bodyWidth.y;
		size.x = bodyWidth.y * texAspect;
	}

	return 0.5f * size;
}

// extraScale: 충돌 범위(body->width)는 그대로 둔 채 화면에 그려지는 크기만 키우고 싶을 때(캐릭터를 더 커 보이게) 사용
static void DrawSprite(Body* body, const Texture& tex, const Vec2& squash, float extraScale = 1.0f)
{
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, tex.glId);

	// PNG 알파 채널(투명 배경)을 실제로 반영하려면 블렌딩을 켜야 한다 - 안 켜면 투명 픽셀도 그냥 불투명하게 칠해짐
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	Mat22 R(body->rotation);
	Vec2 h = FitHalfSizeToTexture(body->width, tex);
	h.x *= squash.x * extraScale;
	h.y *= squash.y * extraScale;

	// 이미지 중심은 body->position(질량중심)이 아니라 body->imageOrigin 지점에 그려야
	// 손으로 맞춘 충돌 도형(이미지 중심 기준으로 측정)과 정확히 겹친다.
	Vec2 center = body->position + R * body->imageOrigin;

	Vec2 v0 = center + R * Vec2(-h.x, -h.y);
	Vec2 v1 = center + R * Vec2( h.x, -h.y);
	Vec2 v2 = center + R * Vec2( h.x,  h.y);
	Vec2 v3 = center + R * Vec2(-h.x,  h.y);

	glBegin(GL_QUADS);
	glTexCoord2f(0.0f, 1.0f); glVertex2f(v0.x, v0.y);
	glTexCoord2f(1.0f, 1.0f); glVertex2f(v1.x, v1.y);
	glTexCoord2f(1.0f, 0.0f); glVertex2f(v2.x, v2.y);
	glTexCoord2f(0.0f, 0.0f); glVertex2f(v3.x, v3.y);
	glEnd();

	glDisable(GL_BLEND);
	glDisable(GL_TEXTURE_2D);
}

// 발판 전용: DrawSprite의 "contain" 맞춤(종횡비 유지)은 가늘고 긴 발판에 쓰면 그림이 극단적으로
// 쪼그라들어(세로 기준으로 맞추면 가로 폭이 몇 픽셀로 줄어듦) 충돌 범위보다 훨씬 작게 보이는 문제가 있었다
// ("발판이 보기와 다르게 넓은 범위의 충돌 처리를 가진다"는 피드백의 원인). 그래서 발판은 종횡비를 유지하지 않고
// body->width를 그대로 꽉 채우되, 가로로는 텍스처 세로 비율에 맞는 타일 크기로 반복시켜 늘어나 보이지 않게 한다.
static void DrawPlatformSprite(Body* body, const Texture& tex)
{
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, tex.glId);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	Mat22 R(body->rotation);
	Vec2 h = 0.5f * body->width;	// 충돌 범위(body->width)를 정확히 그대로 덮음

	float tileRepeat = 1.0f;
	if (tex.width > 0 && tex.height > 0)
	{
		float texAspect = (float)tex.width / (float)tex.height;
		float tileWidth = body->width.y * texAspect;	// 발판 높이에 맞춘 타일 1개의 가로 길이
		if (tileWidth > 0.0001f)
			tileRepeat = body->width.x / tileWidth;
	}

	Vec2 center = body->position + R * body->imageOrigin;

	Vec2 v0 = center + R * Vec2(-h.x, -h.y);
	Vec2 v1 = center + R * Vec2( h.x, -h.y);
	Vec2 v2 = center + R * Vec2( h.x,  h.y);
	Vec2 v3 = center + R * Vec2(-h.x,  h.y);

	glBegin(GL_QUADS);
	glTexCoord2f(0.0f,       1.0f); glVertex2f(v0.x, v0.y);
	glTexCoord2f(tileRepeat, 1.0f); glVertex2f(v1.x, v1.y);
	glTexCoord2f(tileRepeat, 0.0f); glVertex2f(v2.x, v2.y);
	glTexCoord2f(0.0f,       0.0f); glVertex2f(v3.x, v3.y);
	glEnd();

	glDisable(GL_BLEND);
	glDisable(GL_TEXTURE_2D);
}

// 카메라가 줌아웃되어도 항상 화면을 덮도록 넉넉하게 큰 배경판 한 장
static void DrawBackground(const Texture& tex)
{
	if (!tex.valid)
		return;

	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, tex.glId);
	glColor3f(1.0f, 1.0f, 1.0f);

	// 고정 크기 쿼드(세상 좌표)로 그리면 카메라가 줌인될수록 그 중 아주 작은 조각만 보여서 배경이 확대되어 보인다.
	// 그래서 고정 크기 대신 이번 프레임 카메라가 실제로 보고 있는 범위(projLeft/Right/Bottom/Top)에 맞춰 매번 다시 그린다 -
	// 줌이 달라져도 배경은 항상 화면에 꽉 차게 "맞춰" 보인다(월드에 고정된 배경이 아니라 하늘처럼 카메라를 따라다니는 배경).
	glBegin(GL_QUADS);
	glTexCoord2f(0.0f, 1.0f); glVertex2f(projLeft,  projBottom);
	glTexCoord2f(1.0f, 1.0f); glVertex2f(projRight, projBottom);
	glTexCoord2f(1.0f, 0.0f); glVertex2f(projRight, projTop);
	glTexCoord2f(0.0f, 0.0f); glVertex2f(projLeft,  projTop);
	glEnd();

	glDisable(GL_TEXTURE_2D);
}

// 안개(간섭) 특성: 탑 전체를 반투명하게 덮어서 잘 안 보이게 방해
static void DrawFogOverlay(float amount)
{
	if (amount <= 0.0f)
		return;

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(0.85f, 0.85f, 0.9f, amount * 0.75f);

	const float hx = 120.0f;
	const float loY = -20.0f;
	const float hiY = 300.0f;

	glBegin(GL_QUADS);
	glVertex2f(-hx, loY);
	glVertex2f( hx, loY);
	glVertex2f( hx, hiY);
	glVertex2f(-hx, hiY);
	glEnd();

	glColor3f(1.0f, 1.0f, 1.0f);
	glDisable(GL_BLEND);
}

static void ApplyProjection(float zoomValue, float panYValue, float shakeX, float shakeY)
{
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();

	float aspect = float(width) / float(height);
	if (width >= height)
	{
		projLeft = -zoomValue * aspect + shakeX;	projRight = zoomValue * aspect + shakeX;
		projBottom = -zoomValue + panYValue + shakeY;	projTop = zoomValue + panYValue + shakeY;
	}
	else
	{
		projLeft = -zoomValue + shakeX;	projRight = zoomValue + shakeX;
		projBottom = -zoomValue / aspect + panYValue + shakeY;	projTop = zoomValue / aspect + panYValue + shakeY;
	}

	glOrtho(projLeft, projRight, projBottom, projTop, -1.0, 1.0);
}

// 마우스 화면 좌표(좌상단 원점, y-down) -> 현재 카메라 기준 월드 좌표
static Vec2 ScreenToWorld(double mouseX, double mouseY)
{
	float ndcX = (float)(mouseX / (double)width);
	float ndcY = (float)(mouseY / (double)height);
	float worldX = projLeft + ndcX * (projRight - projLeft);
	float worldY = projTop - ndcY * (projTop - projBottom);
	return Vec2(worldX, worldY);
}

// 급강하/회전고정/굳히기/중량화 같은 "캐릭터 성질"만 캐릭터 위에 아이콘으로 표시.
// 돌풍/안개는 캐릭터 특성이 아니라 맵 환경 효과라서 여기서는 그리지 않고 배경 이펙트로 따로 보여줌
static bool TraitHasCharacterIcon(CharacterTrait trait)
{
	return trait == Trait_RapidDescent || trait == Trait_RotationLock || trait == Trait_Solidify || trait == Trait_Heavy;
}

static const ImVec4& GetTraitFallbackColor()
{
	static const ImVec4 color(0.85f, 0.55f, 0.55f, 1.0f);
	return color;
}

// 텍스처 있으면 그 그림을, 없으면 단색 네모를 center 기준 halfSize 정사각형으로 그린다(월드 좌표계, 회전 없이 항상 똑바로)
static void DrawWorldIcon(const Vec2& center, float halfSize, const Texture& tex, const ImVec4& fallbackColor)
{
	if (tex.valid)
	{
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, tex.glId);

		// PNG 알파 채널(아이콘 바깥 투명 배경)을 반영하려면 블렌딩을 켜야 한다 - 안 켜면 투명 픽셀의
		// RGB가 그대로 불투명하게 칠해져서 아이콘 그림 대신 단색 네모(+테두리)처럼 보인다.
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

		glBegin(GL_QUADS);
		glTexCoord2f(0.0f, 1.0f); glVertex2f(center.x - halfSize, center.y - halfSize);
		glTexCoord2f(1.0f, 1.0f); glVertex2f(center.x + halfSize, center.y - halfSize);
		glTexCoord2f(1.0f, 0.0f); glVertex2f(center.x + halfSize, center.y + halfSize);
		glTexCoord2f(0.0f, 0.0f); glVertex2f(center.x - halfSize, center.y + halfSize);
		glEnd();

		glDisable(GL_BLEND);
		glDisable(GL_TEXTURE_2D);
	}
	else
	{
		glColor4f(fallbackColor.x, fallbackColor.y, fallbackColor.z, fallbackColor.w);
		glBegin(GL_QUADS);
		glVertex2f(center.x - halfSize, center.y - halfSize);
		glVertex2f(center.x + halfSize, center.y - halfSize);
		glVertex2f(center.x + halfSize, center.y + halfSize);
		glVertex2f(center.x - halfSize, center.y + halfSize);
		glEnd();
	}

	glColor3f(1.0f, 1.0f, 1.0f);
}

// 캐릭터 오른쪽 위에 특성 아이콘을 그리고, 마우스가 그 위에 있으면 true(호출 쪽에서 툴팁 표시)
static bool DrawCharacterTraitIcon(Body* body, CharacterTrait trait, const Vec2& mouseWorld)
{
	if (!TraitHasCharacterIcon(trait))
		return false;

	const float kIconHalfSize = 0.34f;	// 기존보다 크게(잘 안 보인다는 피드백)
	Vec2 visualCenter = body->position + body->imageOrigin;	// 질량중심이 아니라 그림이 실제로 보이는 중심 기준
	Vec2 center = visualCenter + Vec2(0.5f * body->width.x * 1.05f, 0.5f * body->width.y * 1.05f + 0.5f);	// 훨씬 더 오른쪽 위로

	DrawWorldIcon(center, kIconHalfSize, Assets::GetTraitIconTexture(trait), GetTraitFallbackColor());

	bool hovered = Abs(mouseWorld.x - center.x) <= kIconHalfSize && Abs(mouseWorld.y - center.y) <= kIconHalfSize;
	return hovered;
}

// 돌풍(환경 효과): 배경에 방향성 있는 스트릭 라인이 지나가는 연출. amount(0~1)가 클수록 선명, direction(-1/+1)으로 좌우 결정
static void DrawGustEffect(float amount, float direction)
{
	if (amount <= 0.0f)
		return;

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glLineWidth(2.0f);

	const int kLineCount = 14;
	const float kAreaHalfWidth = 120.0f;
	const float kAreaLoY = -20.0f;
	const float kAreaHiY = 300.0f;
	const float kLineLength = 6.0f;
	const float kWrapWidth = kAreaHalfWidth * 2.0f + kLineLength;
	const float kSpacing = (kAreaHiY - kAreaLoY) / (float)kLineCount;

	for (int i = 0; i < kLineCount; ++i)
	{
		float baseY = kAreaLoY + (float)i * kSpacing;

		float offset = fmodf(gustEffectPhase * direction * 24.0f + (float)i * 11.0f, kWrapWidth);
		if (offset < 0.0f)
			offset += kWrapWidth;

		float x = -kAreaHalfWidth - kLineLength * 0.5f + offset;
		float dx = (direction >= 0.0f) ? kLineLength : -kLineLength;

		glColor4f(0.9f, 0.95f, 1.0f, amount * 0.45f);
		glBegin(GL_LINES);
		glVertex2f(x, baseY);
		glVertex2f(x + dx, baseY + 0.25f);
		glEnd();
	}

	glColor3f(1.0f, 1.0f, 1.0f);
	glLineWidth(1.0f);
	glDisable(GL_BLEND);
}

// 겨울(환경 효과): 화면 맨 위에서부터 눈이 계속 떨어지는 연출.
// 카메라가 줌/팬 되는 월드 좌표 대신 화면 픽셀 좌표(ImGui 배경 드로우리스트)로 그려서,
// 탑이 높아져 카메라가 움직여도 항상 화면 맨 위(y=0)에서 시작해 아래로 떨어지는 것처럼 보인다.
static void DrawSnowEffect(float phase)
{
	ImDrawList* drawList = ImGui::GetOverlayDrawList();	// 이 imgui 버전엔 BackgroundDrawList가 없어서 오버레이 드로우리스트로 화면 전체에 그림

	const int kFlakeCount = 70;
	const float kFallSpeed = 90.0f;	// 초당 픽셀
	const float kSize = 2.5f;
	const ImU32 kColor = IM_COL32(255, 255, 255, 215);

	for (int i = 0; i < kFlakeCount; ++i)
	{
		// 눈송이마다 고정된 가짜-난수 시드(인덱스 기반)로 x 위치·낙하 속도·좌우 흔들림을 다르게 줌
		float seed = (float)i * 37.123f;
		float x = fmodf(seed * 17.0f, (float)width);
		float speed = kFallSpeed * (0.6f + fmodf(seed * 1.7f, 1.0f));
		float sway = sinf(phase * 1.3f + seed) * 12.0f;

		float y = fmodf(phase * speed + seed * 53.0f, (float)height);	// y=0(화면 맨 위)에서 시작해 아래로 흐름
		float fx = x + sway;

		drawList->AddCircleFilled(ImVec2(fx, y), kSize, kColor);
	}
}

// 가을(환경 효과): 추상적인 선 대신 실제 낙엽 이미지가 화면을 가로질러 바람에 날리듯 빙글빙글 돌며 떠다니는 연출.
// 화면 픽셀 좌표 기준(ImGui 오버레이 드로우리스트)이라 카메라 줌/팬과 무관하게 항상 같은 느낌으로 보인다.
static void DrawAutumnWindEffect(float phase, const Texture& leafTex)
{
	if (!leafTex.valid)
		return;

	ImDrawList* drawList = ImGui::GetOverlayDrawList();
	ImTextureID texId = (ImTextureID)(intptr_t)leafTex.glId;

	const int kLeafCount = 10;
	const float kBaseSize = 34.0f;
	const float kDriftSpeed = 60.0f;	// 화면을 가로지르는 속도(초당 픽셀)
	const float kBobAmount = 16.0f;	// 위아래로 살랑거리는 폭
	const float kSpinSpeed = 1.4f;		// 초당 회전 위상

	for (int i = 0; i < kLeafCount; ++i)
	{
		float seed = (float)i * 53.731f;
		float laneY = fmodf(seed * 29.0f, (float)height);
		float speed = kDriftSpeed * (0.6f + fmodf(seed * 1.3f, 1.0f));
		float size = kBaseSize * (0.7f + fmodf(seed * 2.1f, 0.6f));

		float wrapWidth = (float)width + size * 2.0f;
		float x = fmodf(phase * speed + seed * 41.0f, wrapWidth) - size;
		float y = laneY + sinf(phase * 0.9f + seed) * kBobAmount;
		float angle = phase * kSpinSpeed + seed;

		float hs = size * 0.5f;
		float ca = cosf(angle) * hs;
		float sa = sinf(angle) * hs;

		ImVec2 p0(x - ca + sa, y - sa - ca);
		ImVec2 p1(x + ca + sa, y + sa - ca);
		ImVec2 p2(x + ca - sa, y + sa + ca);
		ImVec2 p3(x - ca - sa, y - sa + ca);

		drawList->AddImageQuad(texId, p0, p1, p2, p3,
			ImVec2(0.0f, 0.0f), ImVec2(1.0f, 0.0f), ImVec2(1.0f, 1.0f), ImVec2(0.0f, 1.0f),
			IM_COL32(255, 255, 255, 230));
	}
}

static void Keyboard(GLFWwindow* window, int key, int scancode, int action, int mods)
{
	if (action != GLFW_PRESS)
	{
		return;
	}

	switch (key)
	{
	case GLFW_KEY_ESCAPE:
		// Quit
		glfwSetWindowShouldClose(mainWindow, GL_TRUE);
		break;

	case GLFW_KEY_F5:
		game.Init();
		StopAllSounds();
		break;

	case GLFW_KEY_1:
		game.LoadStage(0);
		StopAllSounds();
		break;

	case GLFW_KEY_2:
		game.LoadStage(1);
		StopAllSounds();
		break;

	case GLFW_KEY_3:
		game.LoadStage(2);
		StopAllSounds();
		break;

	case GLFW_KEY_4:
		game.LoadStage(3);
		StopAllSounds();
		break;

	case GLFW_KEY_5:
		game.LoadStage(4);
		StopAllSounds();
		break;

	case GLFW_KEY_A:
		World::accumulateImpulses = !World::accumulateImpulses;
		break;

	case GLFW_KEY_P:
		World::positionCorrection = !World::positionCorrection;
		break;

	case GLFW_KEY_W:
		World::warmStarting = !World::warmStarting;
		break;

	case GLFW_KEY_R:
		game.RequestReroll();	// 가방/대기열 리롤(판당 kMaxRerolls회) - 대기열은 미리보기 전용이라 교체 기능은 없음
		break;

	case GLFW_KEY_MINUS:
		AdjustSoundVolume(-0.1f);	// 사운드 볼륨 감소
		break;

	case GLFW_KEY_EQUAL:
		AdjustSoundVolume(0.1f);	// 사운드 볼륨 증가
		break;

	case GLFW_KEY_G:
		showCollisionDebug = !showCollisionDebug;	// 스프라이트 위에 실제 충돌 와이어프레임 겹쳐 그리기 토글
		break;
	}
}

// 매 프레임 키 상태 직접 읽음 (콜백은 누른 순간만 알림)
static GameInput PollGameInput(GLFWwindow* window)
{
	GameInput input;

	if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
		input.moveAxis -= 1.0f;
	if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
		input.moveAxis += 1.0f;

	if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS)
		input.rotateAxis += 1.0f;
	if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS)
		input.rotateAxis -= 1.0f;

	input.dropPressed = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;

	return input;
}

static void Reshape(GLFWwindow*, int w, int h)
{
	width = w;
	height = h > 0 ? h : 1;

	glViewport(0, 0, width, height);
	// 투영행렬은 매 프레임 ApplyProjection()에서 다시 계산한다(카메라가 계속 움직이므로)
}

int main(int, char**)
{
	glfwSetErrorCallback(glfwErrorCallback);

	if (glfwInit() == 0)
	{
		fprintf(stderr, "Failed to initialize GLFW\n");
		return -1;
	}

	mainWindow = glfwCreateWindow(width, height, "The Character's Mask", NULL, NULL);
	if (mainWindow == NULL)
	{
		fprintf(stderr, "Failed to open GLFW mainWindow.\n");
		glfwTerminate();
		return -1;
	}

	glfwMakeContextCurrent(mainWindow);

	// Load OpenGL functions using glad
	int gladStatus = gladLoadGL();
	if (gladStatus == 0)
	{
		fprintf(stderr, "Failed to load OpenGL.\n");
		glfwTerminate();
		return -1;
	}

	glfwSwapInterval(1);
	glfwSetWindowSizeCallback(mainWindow, Reshape);
	glfwSetKeyCallback(mainWindow, Keyboard);

	float xscale, yscale;
	glfwGetWindowContentScale(mainWindow, &xscale, &yscale);
	float uiScale = xscale;

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui::StyleColorsClassic();

	// 한글 툴팁 표시용 - ImGui 기본 내장 폰트는 한글 글리프가 없어서 그냥 두면 빈 칸으로 보임.
	// 윈도우 한글판에는 맑은 고딕이 항상 있으니 그걸 로드하고, 없으면(다른 언어판 등) 기본 폰트로 폴백.
	ImGuiIO& io = ImGui::GetIO();
	ImFont* koreanFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\malgun.ttf", 18.0f, NULL, io.Fonts->GetGlyphRangesKorean());
	if (!koreanFont)
		koreanFont = io.Fonts->AddFontDefault();

	// 캐쥬얼한 느낌의 조작키 HUD용 - 맑은 고딕 굵게를 더 크게(없으면 위에서 로드한 폰트로 폴백)
	casualFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\malgunbd.ttf", 24.0f, NULL, io.Fonts->GetGlyphRangesKorean());
	if (!casualFont)
		casualFont = koreanFont;

	ImGui_ImplGlfw_InitForOpenGL(mainWindow, true);
	ImGui_ImplOpenGL2_Init();
	io.FontGlobalScale = uiScale;

	glViewport(0, 0, width, height);
	ApplyProjection(currentZoom, currentPanY, 0.0f, 0.0f);

	game.Init();

	while (!glfwWindowShouldClose(mainWindow))
	{
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		ImGui_ImplOpenGL2_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();

		// Globally position text
		ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f));
		ImGui::Begin("Overlay", NULL, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar);
		ImGui::End();

		DrawText(5, 5, "The Character's Mask", ImVec4(1.0f, 0.55f, 0.25f, 1.0f));
		DrawText(5, 35, "<- -> 이동 · Q/E 회전 · Space 떨어뜨리기", ImVec4(0.4f, 0.85f, 0.8f, 1.0f));
		DrawText(5, 65, "R 리롤 · 1~5 스테이지 선택 · F5 다시하기 · Esc 종료", ImVec4(0.85f, 0.6f, 0.95f, 1.0f));
		DrawText(5, 95, "- / = 음량 조절 · G 충돌 범위 보기", ImVec4(0.75f, 0.9f, 0.45f, 1.0f));

		char stageBuffer[64];
		sprintf(stageBuffer, "스테이지 %d: %s", game.GetStageIndex() + 1, game.GetStageName());
		DrawText(5, 130, stageBuffer, ImVec4(0.55f, 0.75f, 1.0f, 1.0f));

		char heightBuffer[64];
		sprintf(heightBuffer, "높이: %.2f", game.GetHeightScore());
		DrawText(5, 160, heightBuffer, ImVec4(0.6f, 0.9f, 0.6f, 1.0f));

		char volumeBuffer[32];
		sprintf(volumeBuffer, "음량: %d%%", (int)(GetSoundVolume() * 100.0f + 0.5f));
		DrawText(5, 190, volumeBuffer, ImVec4(1.0f, 0.8f, 0.5f, 1.0f));

		if (game.IsGameOver())
			DrawText(5, 225, "게임 오버! R 키를 눌러 다시 시작하세요.", ImVec4(1.0f, 0.4f, 0.4f, 1.0f));

		DrawQueuePanel(game);

		game.Update(timeStep, PollGameInput(mainWindow));
		UpdateSounds();	// loop 채널들의 재생이 끝났으면 다시 재생시켜 루프를 흉내냄(Sound.cpp 참고)

		const FrameEvents& events = game.GetFrameEvents();
		if (events.dropped)
			PlaySoundEffect(Assets::GetDropSoundPath());
		if (events.gameOverNewlyTriggered)
			PlaySoundEffect(Assets::GetGameOverSoundPath());

		// 땅이든 다른 캐릭터든, 부딪힌 캐릭터는 각자 자기 종류의 소리를 낸다.
		// 캐릭터마다 독립된 사운드 채널(핸들)을 들고 있어서, 여러 캐릭터가 동시에 부딪혀도 소리가
		// 서로를 끊지 않고 실제로 겹쳐 들린다(Sound.cpp의 다중 채널 참고).
		for (size_t i = 0; i < events.impactSoundEvents.size(); ++i)
		{
			const SoundImpactEvent& e = events.impactSoundEvents[i];
			SoundHandle handle = PlaySoundEffect(Assets::GetCharacterImpactSoundPath(e.kind), true);
			e.character->SetSoundHandle(handle);
		}
		for (size_t i = 0; i < events.stoppedSoundCharacters.size(); ++i)
			StopSoundEffect(events.stoppedSoundCharacters[i]->GetSoundHandle());

		// 탑이 높아질수록 줌아웃 + 위로 패닝(목표치로 매 프레임 지수 보간)
		float targetZoom = Clamp(kBaseZoom + game.GetHeightScore() * kZoomPerHeight, kBaseZoom, kMaxZoom);
		float targetPanY = kBasePanY + game.GetHeightScore() * kPanPerHeight;
		float lerpFactor = 1.0f - expf(-kCameraLerpSpeed * timeStep);
		currentZoom += (targetZoom - currentZoom) * lerpFactor;
		currentPanY += (targetPanY - currentPanY) * lerpFactor;

		// 착지 충격이 강할수록 화면이 크게 흔들렸다가 감쇠
		if (events.maxImpactStrength > 0.0f)
			shakeMagnitude = Max(shakeMagnitude, events.maxImpactStrength * kShakeImpulseScale);
		shakeMagnitude *= expf(-kShakeDecayPerSecond * timeStep);
		if (shakeMagnitude < 0.001f)
			shakeMagnitude = 0.0f;

		float shakeX = shakeMagnitude * ((float)(rand() % 2001 - 1000) / 1000.0f);
		float shakeY = shakeMagnitude * ((float)(rand() % 2001 - 1000) / 1000.0f);

		ApplyProjection(currentZoom, currentPanY, shakeX, shakeY);

		glMatrixMode(GL_MODELVIEW);
		glLoadIdentity();

		StageSeason season = game.GetSeason();

		DrawBackground(Assets::GetBackgroundTexture(season));

		gustEffectPhase += timeStep;
		DrawGustEffect(game.GetGustAmount(), game.GetGustDirection());	// Trait_Gust(특성) 한 턴짜리 돌풍 연출
		if (season == Season_Autumn)
			DrawAutumnWindEffect(gustEffectPhase, Assets::GetAutumnLeafTexture());	// 가을 스테이지 내내 나오는 낙엽 연출
		if (game.IsSnowing())	// 겨울눈 특성이 터져서 "눈 오는 상태"일 때만(스테이지 계절과 무관)
			DrawSnowEffect(gustEffectPhase);

		const Texture& platformTex = Assets::GetPlatformTexture(season);
		for (int i = 0; i < game.GetPlatformBodyCount(); ++i)
		{
			Body* platformBody = game.GetPlatformBodies() + i;
			if (platformTex.valid)
			{
				DrawPlatformSprite(platformBody, platformTex);
				if (showCollisionDebug)
					DrawBody(platformBody);	// G키: 발판도 실제 충돌 와이어프레임을 겹쳐 그려서 그림과 비교 가능
			}
			else
				DrawBody(platformBody);
		}

		double mouseX, mouseY;
		glfwGetCursorPos(mainWindow, &mouseX, &mouseY);
		Vec2 mouseWorld = ScreenToWorld(mouseX, mouseY);
		CharacterTrait hoveredTrait = Trait_None;

		const std::vector<Character*>& characters = game.GetCharacters();
		for (size_t i = 0; i < characters.size(); ++i)
		{
			Character* c = characters[i];

			// 평소엔 기본 이미지, 충돌 직후 잠깐은 충돌 이미지(없으면 기본 이미지 유지)
			const Texture* charTex = &Assets::GetCharacterTexture(c->GetKind());
			if (c->IsShowingImpactPose())
			{
				const Texture& impactTex = Assets::GetCharacterImpactTexture(c->GetKind());
				if (impactTex.valid)
					charTex = &impactTex;
			}

			if (charTex->valid)
			{
				// 그림을 충돌 범위보다 크게 그리면(과거엔 1.3배) 비주얼과 충돌이 어긋나 보인다는 피드백이 반복돼서
				// 1.0(그림=충돌 범위 그대로)으로 되돌림 - "캐릭터 사진과 충돌범위가 같아야 한다"는 요구사항이 우선.
				DrawSprite(c->GetBody(), *charTex, c->GetSquashScale(), 1.0f);
				if (showCollisionDebug)
					DrawBody(c->GetBody());	// 실제 충돌 도형을 그림 위에 겹쳐 그려서 둘이 맞는지 바로 비교 가능
			}
			else
			{
				DrawBody(c->GetBody());
			}

			if (DrawCharacterTraitIcon(c->GetBody(), c->GetTrait(), mouseWorld))
				hoveredTrait = c->GetTrait();
		}

		if (hoveredTrait != Trait_None)
			ImGui::SetTooltip("%s", GetTraitDescription(hoveredTrait));

		DrawFogOverlay(game.GetFogAmount());

		ImGui::Render();
		ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());

		glfwPollEvents();
		glfwSwapBuffers(mainWindow);
	}

	glfwTerminate();
	return 0;
}

#if 0
// ============================================================================
// 원래 box2d-lite 샘플에 있던 데모 코드
// ============================================================================

namespace
{
	Body demoBodies[200];
	Joint demoJoints[100];

	Body* bomb = NULL;

	int demoNumBodies = 0;
	int demoNumJoints = 0;

	int demoIndex = 0;

	World demoWorld(Vec2(0.0f, -10.0f), 10);
}

static void DrawDemoBody(Body* body)
{
	Mat22 R(body->rotation);
	Vec2 x = body->position;
	Vec2 h = 0.5f * body->width;

	Vec2 v1 = x + R * Vec2(-h.x, -h.y);
	Vec2 v2 = x + R * Vec2( h.x, -h.y);
	Vec2 v3 = x + R * Vec2( h.x,  h.y);
	Vec2 v4 = x + R * Vec2(-h.x,  h.y);

	if (body == bomb)
		glColor3f(0.4f, 0.9f, 0.4f);
	else
		glColor3f(0.8f, 0.8f, 0.9f);

	glBegin(GL_LINE_LOOP);
	glVertex2f(v1.x, v1.y);
	glVertex2f(v2.x, v2.y);
	glVertex2f(v3.x, v3.y);
	glVertex2f(v4.x, v4.y);
	glEnd();
}

static void DrawJoint(Joint* joint)
{
	Body* b1 = joint->body1;
	Body* b2 = joint->body2;

	Mat22 R1(b1->rotation);
	Mat22 R2(b2->rotation);

	Vec2 x1 = b1->position;
	Vec2 p1 = x1 + R1 * joint->localAnchor1;

	Vec2 x2 = b2->position;
	Vec2 p2 = x2 + R2 * joint->localAnchor2;

	glColor3f(0.5f, 0.5f, 0.8f);
	glBegin(GL_LINES);
	glVertex2f(x1.x, x1.y);
	glVertex2f(p1.x, p1.y);
	glVertex2f(x2.x, x2.y);
	glVertex2f(p2.x, p2.y);
	glEnd();
}

static void LaunchBomb()
{
	if (!bomb)
	{
		bomb = demoBodies + demoNumBodies;
		bomb->Set(Vec2(1.0f, 1.0f), 50.0f);
		bomb->friction = 0.2f;
		demoWorld.Add(bomb);
		++demoNumBodies;
	}

	bomb->position.Set(Random(-15.0f, 15.0f), 15.0f);
	bomb->rotation = Random(-1.5f, 1.5f);
	bomb->velocity = -1.5f * bomb->position;
	bomb->angularVelocity = Random(-20.0f, 20.0f);
}

// Single box
static void Demo1(Body* b, Joint* j)
{
	b->Set(Vec2(100.0f, 20.0f), FLT_MAX);
	b->position.Set(0.0f, -0.5f * b->width.y);
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	b->Set(Vec2(1.0f, 1.0f), 200.0f);
	b->position.Set(0.0f, 4.0f);
	demoWorld.Add(b);
	++b; ++demoNumBodies;
}

// A simple pendulum
static void Demo2(Body* b, Joint* j)
{
	Body* b1 = b + 0;
	b1->Set(Vec2(100.0f, 20.0f), FLT_MAX);
	b1->friction = 0.2f;
	b1->position.Set(0.0f, -0.5f * b1->width.y);
	b1->rotation = 0.0f;
	demoWorld.Add(b1);

	Body* b2 = b + 1;
	b2->Set(Vec2(1.0f, 1.0f), 100.0f);
	b2->friction = 0.2f;
	b2->position.Set(9.0f, 11.0f);
	b2->rotation = 0.0f;
	demoWorld.Add(b2);

	demoNumBodies += 2;

	j->Set(b1, b2, Vec2(0.0f, 11.0f));
	demoWorld.Add(j);

	demoNumJoints += 1;
}

// Varying friction coefficients
static void Demo3(Body* b, Joint* j)
{
	b->Set(Vec2(100.0f, 20.0f), FLT_MAX);
	b->position.Set(0.0f, -0.5f * b->width.y);
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	b->Set(Vec2(13.0f, 0.25f), FLT_MAX);
	b->position.Set(-2.0f, 11.0f);
	b->rotation = -0.25f;
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	b->Set(Vec2(0.25f, 1.0f), FLT_MAX);
	b->position.Set(5.25f, 9.5f);
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	b->Set(Vec2(13.0f, 0.25f), FLT_MAX);
	b->position.Set(2.0f, 7.0f);
	b->rotation = 0.25f;
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	b->Set(Vec2(0.25f, 1.0f), FLT_MAX);
	b->position.Set(-5.25f, 5.5f);
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	b->Set(Vec2(13.0f, 0.25f), FLT_MAX);
	b->position.Set(-2.0f, 3.0f);
	b->rotation = -0.25f;
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	float friction[5] = {0.75f, 0.5f, 0.35f, 0.1f, 0.0f};
	for (int i = 0; i < 5; ++i)
	{
		b->Set(Vec2(0.5f, 0.5f), 25.0f);
		b->friction = friction[i];
		b->position.Set(-7.5f + 2.0f * i, 14.0f);
		demoWorld.Add(b);
		++b; ++demoNumBodies;
	}
}

// A vertical stack
static void Demo4(Body* b, Joint* j)
{
	b->Set(Vec2(100.0f, 20.0f), FLT_MAX);
	b->friction = 0.2f;
	b->position.Set(0.0f, -0.5f * b->width.y);
	b->rotation = 0.0f;
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	for (int i = 0; i < 10; ++i)
	{
		b->Set(Vec2(1.0f, 1.0f), 1.0f);
		b->friction = 0.2f;
		float x = Random(-0.1f, 0.1f);
		b->position.Set(x, 0.51f + 1.05f * i);
		demoWorld.Add(b);
		++b; ++demoNumBodies;
	}
}

// A pyramid
static void Demo5(Body* b, Joint* j)
{
	b->Set(Vec2(100.0f, 20.0f), FLT_MAX);
	b->friction = 0.2f;
	b->position.Set(0.0f, -0.5f * b->width.y);
	b->rotation = 0.0f;
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	Vec2 x(-6.0f, 0.75f);
	Vec2 y;

	for (int i = 0; i < 12; ++i)
	{
		y = x;

		for (int j = i; j < 12; ++j)
		{
			b->Set(Vec2(1.0f, 1.0f), 10.0f);
			b->friction = 0.2f;
			b->position = y;
			demoWorld.Add(b);
			++b; ++demoNumBodies;

			y += Vec2(1.125f, 0.0f);
		}

		x += Vec2(0.5625f, 2.0f);
	}
}

// A teeter
static void Demo6(Body* b, Joint* j)
{
	Body* b1 = b + 0;
	b1->Set(Vec2(100.0f, 20.0f), FLT_MAX);
	b1->position.Set(0.0f, -0.5f * b1->width.y);
	demoWorld.Add(b1);

	Body* b2 = b + 1;
	b2->Set(Vec2(12.0f, 0.25f), 100.0f);
	b2->position.Set(0.0f, 1.0f);
	demoWorld.Add(b2);

	Body* b3 = b + 2;
	b3->Set(Vec2(0.5f, 0.5f), 25.0f);
	b3->position.Set(-5.0f, 2.0f);
	demoWorld.Add(b3);

	Body* b4 = b + 3;
	b4->Set(Vec2(0.5f, 0.5f), 25.0f);
	b4->position.Set(-5.5f, 2.0f);
	demoWorld.Add(b4);

	Body* b5 = b + 4;
	b5->Set(Vec2(1.0f, 1.0f), 100.0f);
	b5->position.Set(5.5f, 15.0f);
	demoWorld.Add(b5);

	demoNumBodies += 5;

	j->Set(b1, b2, Vec2(0.0f, 1.0f));
	demoWorld.Add(j);

	demoNumJoints += 1;
}

// A suspension bridge
static void Demo7(Body* b, Joint* j)
{
	b->Set(Vec2(100.0f, 20.0f), FLT_MAX);
	b->friction = 0.2f;
	b->position.Set(0.0f, -0.5f * b->width.y);
	b->rotation = 0.0f;
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	const int numPlanks = 15;
	float mass = 50.0f;

	for (int i = 0; i < numPlanks; ++i)
	{
		b->Set(Vec2(1.0f, 0.25f), mass);
		b->friction = 0.2f;
		b->position.Set(-8.5f + 1.25f * i, 5.0f);
		demoWorld.Add(b);
		++b; ++demoNumBodies;
	}

	// Tuning
	float frequencyHz = 2.0f;
	float dampingRatio = 0.7f;

	// frequency in radians
	float omega = 2.0f * k_pi * frequencyHz;

	// damping coefficient
	float d = 2.0f * mass * dampingRatio * omega;

	// spring stifness
	float k = mass * omega * omega;

	// magic formulas
	float softness = 1.0f / (d + timeStep * k);
	float biasFactor = timeStep * k / (d + timeStep * k);

	for (int i = 0; i < numPlanks; ++i)
	{
		j->Set(demoBodies+i, demoBodies+i+1, Vec2(-9.125f + 1.25f * i, 5.0f));
		j->softness = softness;
		j->biasFactor = biasFactor;

		demoWorld.Add(j);
		++j; ++demoNumJoints;
	}

	j->Set(demoBodies + numPlanks, demoBodies, Vec2(-9.125f + 1.25f * numPlanks, 5.0f));
	j->softness = softness;
	j->biasFactor = biasFactor;
	demoWorld.Add(j);
	++j; ++demoNumJoints;
}

// Dominos
static void Demo8(Body* b, Joint* j)
{
	Body* b1 = b;
	b->Set(Vec2(100.0f, 20.0f), FLT_MAX);
	b->position.Set(0.0f, -0.5f * b->width.y);
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	b->Set(Vec2(12.0f, 0.5f), FLT_MAX);
	b->position.Set(-1.5f, 10.0f);
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	for (int i = 0; i < 10; ++i)
	{
		b->Set(Vec2(0.2f, 2.0f), 10.0f);
		b->position.Set(-6.0f + 1.0f * i, 11.125f);
		b->friction = 0.1f;
		demoWorld.Add(b);
		++b; ++demoNumBodies;
	}

	b->Set(Vec2(14.0f, 0.5f), FLT_MAX);
	b->position.Set(1.0f, 6.0f);
	b->rotation = 0.3f;
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	Body* b2 = b;
	b->Set(Vec2(0.5f, 3.0f), FLT_MAX);
	b->position.Set(-7.0f, 4.0f);
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	Body* b3 = b;
	b->Set(Vec2(12.0f, 0.25f), 20.0f);
	b->position.Set(-0.9f, 1.0f);
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	j->Set(b1, b3, Vec2(-2.0f, 1.0f));
	demoWorld.Add(j);
	++j; ++demoNumJoints;

	Body* b4 = b;
	b->Set(Vec2(0.5f, 0.5f), 10.0f);
	b->position.Set(-10.0f, 15.0f);
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	j->Set(b2, b4, Vec2(-7.0f, 15.0f));
	demoWorld.Add(j);
	++j; ++demoNumJoints;

	Body* b5 = b;
	b->Set(Vec2(2.0f, 2.0f), 20.0f);
	b->position.Set(6.0f, 2.5f);
	b->friction = 0.1f;
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	j->Set(b1, b5, Vec2(6.0f, 2.6f));
	demoWorld.Add(j);
	++j; ++demoNumJoints;

	Body* b6 = b;
	b->Set(Vec2(2.0f, 0.2f), 10.0f);
	b->position.Set(6.0f, 3.6f);
	demoWorld.Add(b);
	++b; ++demoNumBodies;

	j->Set(b5, b6, Vec2(7.0f, 3.5f));
	demoWorld.Add(j);
	++j; ++demoNumJoints;
}

// A multi-pendulum
static void Demo9(Body* b, Joint* j)
{
	b->Set(Vec2(100.0f, 20.0f), FLT_MAX);
	b->friction = 0.2f;
	b->position.Set(0.0f, -0.5f * b->width.y);
	b->rotation = 0.0f;
	demoWorld.Add(b);

	Body * b1 = b;
	++b;
	++demoNumBodies;

	float mass = 10.0f;

	// Tuning
	float frequencyHz = 4.0f;
	float dampingRatio = 0.7f;

	// frequency in radians
	float omega = 2.0f * k_pi * frequencyHz;

	// damping coefficient
	float d = 2.0f * mass * dampingRatio * omega;

	// spring stiffness
	float k = mass * omega * omega;

	// magic formulas
	float softness = 1.0f / (d + timeStep * k);
	float biasFactor = timeStep * k / (d + timeStep * k);

	const float y = 12.0f;

	for (int i = 0; i < 15; ++i)
	{
		Vec2 x(0.5f + i, y);
		b->Set(Vec2(0.75f, 0.25f), mass);
		b->friction = 0.2f;
		b->position = x;
		b->rotation = 0.0f;
		demoWorld.Add(b);

		j->Set(b1, b, Vec2(float(i), y));
		j->softness = softness;
		j->biasFactor = biasFactor;
		demoWorld.Add(j);

		b1 = b;
		++b;
		++demoNumBodies;
		++j;
		++demoNumJoints;
	}
}

void (*demos[])(Body* b, Joint* j) = {Demo1, Demo2, Demo3, Demo4, Demo5, Demo6, Demo7, Demo8, Demo9};
const char* demoStrings[] = {
	"Demo 1: A Single Box",
	"Demo 2: Simple Pendulum",
	"Demo 3: Varying Friction Coefficients",
	"Demo 4: Randomized Stacking",
	"Demo 5: Pyramid Stacking",
	"Demo 6: A Teeter",
	"Demo 7: A Suspension Bridge",
	"Demo 8: Dominos",
	"Demo 9: Multi-pendulum"};

static void InitDemo(int index)
{
	demoWorld.Clear();
	demoNumBodies = 0;
	demoNumJoints = 0;
	bomb = NULL;

	demoIndex = index;
	demos[index](demoBodies, demoJoints);
}

// 원래 샘플의 Keyboard: 숫자 1-9로 데모 전환, Space로 폭탄 발사
// 지금은 숫자 1-4가 스테이지 선택, Space가 드롭으로 재배정되어 있어 함께 쓸 수 없음
static void DemoKeyboard(GLFWwindow* window, int key, int scancode, int action, int mods)
{
	if (action != GLFW_PRESS)
	{
		return;
	}

	switch (key)
	{
	case GLFW_KEY_ESCAPE:
		glfwSetWindowShouldClose(mainWindow, GL_TRUE);
		break;

	case '1': case '2': case '3': case '4': case '5':
	case '6': case '7': case '8': case '9':
		InitDemo(key - GLFW_KEY_1);
		break;

	case GLFW_KEY_A:
		World::accumulateImpulses = !World::accumulateImpulses;
		break;

	case GLFW_KEY_P:
		World::positionCorrection = !World::positionCorrection;
		break;

	case GLFW_KEY_W:
		World::warmStarting = !World::warmStarting;
		break;

	case GLFW_KEY_SPACE:
		LaunchBomb();
		break;
	}
}

// main() 안에서 데모를 돌리려면 InitDemo(0) 호출 + 아래 루프 내용으로 교체 필요:
//
//   demoWorld.Step(timeStep);
//   for (int i = 0; i < demoNumBodies; ++i) DrawDemoBody(demoBodies + i);
//   for (int i = 0; i < demoNumJoints; ++i) DrawJoint(demoJoints + i);
//   접촉점 디버그 점:
//   glPointSize(4.0f);
//   glColor3f(1.0f, 0.0f, 0.0f);
//   glBegin(GL_POINTS);
//   std::map<ArbiterKey, Arbiter>::const_iterator iter;
//   for (iter = demoWorld.arbiters.begin(); iter != demoWorld.arbiters.end(); ++iter)
//   {
//       const Arbiter& arbiter = iter->second;
//       for (int i = 0; i < arbiter.numContacts; ++i)
//       {
//           Vec2 p = arbiter.contacts[i].position;
//           glVertex2f(p.x, p.y);
//       }
//   }
//   glEnd();
//   glPointSize(1.0f);
#endif
