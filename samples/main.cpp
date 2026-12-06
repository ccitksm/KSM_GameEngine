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

	const float kBaseZoom = 10.0f;
	const float kMaxZoom = 40.0f;
	const float kZoomPerHeight = 0.5f;
	const float kBasePanY = 8.0f;
	const float kPanPerHeight = 0.55f;
	const float kCameraLerpSpeed = 3.0f;

	float currentZoom = kBaseZoom;
	float currentPanY = kBasePanY;

	const float kShakeImpulseScale = 0.5f;
	const float kShakeDecayPerSecond = 7.0f;
	float shakeMagnitude = 0.0f;

	float projLeft = -1.0f, projRight = 1.0f, projBottom = -1.0f, projTop = 1.0f;

	bool showCollisionDebug = false;

	float gustEffectPhase = 0.0f;

	ImFont* casualFont = NULL;
}

static void glfwErrorCallback(int error, const char* description)
{
	printf("GLFW error %d: %s\n", error, description);
}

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
		float hue = fmodf((float)kind * 0.61803398875f, 1.0f);
		ImVec4 color = (ImVec4)ImColor::HSV(hue, 0.55f, 1.0f);

		char label[2] = { GetCharacterKindName(kind)[0], '\0' };
		ImGui::PushStyleColor(ImGuiCol_Button, color);
		ImGui::Button(label, ImVec2(size, size));
		ImGui::PopStyleColor();
	}

	ImGui::PopID();
}

static void DrawQueuePanel(Game& game)
{
	ImGui::SetNextWindowPos(ImVec2((float)width - 10.0f, 10.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
	ImGui::Begin("QueueOverlay", NULL, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar);

	char header[32];
	sprintf(header, "Next (R: Reroll x%d)", game.GetRerollsLeft());
	ImGui::TextColored(ImColor(230, 153, 153, 255), "%s", header);

	for (int i = 0; i < game.GetQueuePreviewCount(); ++i)
		DrawCharacterKindIcon(game.GetQueuePreview(i), 32.0f, i);

	ImGui::End();
}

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

static void DrawSprite(Body* body, const Texture& tex, const Vec2& squash, float extraScale = 1.0f)
{
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, tex.glId);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	Mat22 R(body->rotation);
	Vec2 h = FitHalfSizeToTexture(body->width, tex);
	h.x *= squash.x * extraScale;
	h.y *= squash.y * extraScale;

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

static void DrawPlatformSprite(Body* body, const Texture& tex)
{
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, tex.glId);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	Mat22 R(body->rotation);
	Vec2 h = 0.5f * body->width;

	float tileRepeat = 1.0f;
	if (tex.width > 0 && tex.height > 0)
	{
		float texAspect = (float)tex.width / (float)tex.height;
		float tileWidth = body->width.y * texAspect;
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

static void DrawBackground(const Texture& tex)
{
	if (!tex.valid)
		return;

	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, tex.glId);
	glColor3f(1.0f, 1.0f, 1.0f);

	glBegin(GL_QUADS);
	glTexCoord2f(0.0f, 1.0f); glVertex2f(projLeft,  projBottom);
	glTexCoord2f(1.0f, 1.0f); glVertex2f(projRight, projBottom);
	glTexCoord2f(1.0f, 0.0f); glVertex2f(projRight, projTop);
	glTexCoord2f(0.0f, 0.0f); glVertex2f(projLeft,  projTop);
	glEnd();

	glDisable(GL_TEXTURE_2D);
}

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

static Vec2 ScreenToWorld(double mouseX, double mouseY)
{
	float ndcX = (float)(mouseX / (double)width);
	float ndcY = (float)(mouseY / (double)height);
	float worldX = projLeft + ndcX * (projRight - projLeft);
	float worldY = projTop - ndcY * (projTop - projBottom);
	return Vec2(worldX, worldY);
}

static bool TraitHasCharacterIcon(CharacterTrait trait)
{
	return trait == Trait_RapidDescent || trait == Trait_RotationLock || trait == Trait_Solidify || trait == Trait_Heavy;
}

static const ImVec4& GetTraitFallbackColor()
{
	static const ImVec4 color(0.85f, 0.55f, 0.55f, 1.0f);
	return color;
}

static void DrawWorldIcon(const Vec2& center, float halfSize, const Texture& tex, const ImVec4& fallbackColor)
{
	if (tex.valid)
	{
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, tex.glId);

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

static bool DrawCharacterTraitIcon(Body* body, CharacterTrait trait, const Vec2& mouseWorld)
{
	if (!TraitHasCharacterIcon(trait))
		return false;

	const float kIconHalfSize = 0.34f;
	Vec2 visualCenter = body->position + body->imageOrigin;
	Vec2 center = visualCenter + Vec2(0.5f * body->width.x * 1.05f, 0.5f * body->width.y * 1.05f + 0.5f);

	DrawWorldIcon(center, kIconHalfSize, Assets::GetTraitIconTexture(trait), GetTraitFallbackColor());

	bool hovered = Abs(mouseWorld.x - center.x) <= kIconHalfSize && Abs(mouseWorld.y - center.y) <= kIconHalfSize;
	return hovered;
}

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

static void DrawSnowEffect(float phase)
{
	ImDrawList* drawList = ImGui::GetOverlayDrawList();

	const int kFlakeCount = 70;
	const float kFallSpeed = 90.0f;
	const float kSize = 2.5f;
	const ImU32 kColor = IM_COL32(255, 255, 255, 215);

	for (int i = 0; i < kFlakeCount; ++i)
	{
		float seed = (float)i * 37.123f;
		float x = fmodf(seed * 17.0f, (float)width);
		float speed = kFallSpeed * (0.6f + fmodf(seed * 1.7f, 1.0f));
		float sway = sinf(phase * 1.3f + seed) * 12.0f;

		float y = fmodf(phase * speed + seed * 53.0f, (float)height);
		float fx = x + sway;

		drawList->AddCircleFilled(ImVec2(fx, y), kSize, kColor);
	}
}

static void DrawAutumnWindEffect(float phase, const Texture& leafTex)
{
	if (!leafTex.valid)
		return;

	ImDrawList* drawList = ImGui::GetOverlayDrawList();
	ImTextureID texId = (ImTextureID)(intptr_t)leafTex.glId;

	const int kLeafCount = 10;
	const float kBaseSize = 34.0f;
	const float kDriftSpeed = 60.0f;
	const float kBobAmount = 16.0f;
	const float kSpinSpeed = 1.4f;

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
		game.RequestReroll();
		break;

	case GLFW_KEY_MINUS:
		AdjustSoundVolume(-0.1f);
		break;

	case GLFW_KEY_EQUAL:
		AdjustSoundVolume(0.1f);
		break;

	case GLFW_KEY_G:
		showCollisionDebug = !showCollisionDebug;
		break;
	}
}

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

	ImGuiIO& io = ImGui::GetIO();
	ImFont* koreanFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\malgun.ttf", 18.0f, NULL, io.Fonts->GetGlyphRangesKorean());
	if (!koreanFont)
		koreanFont = io.Fonts->AddFontDefault();

	casualFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\malgunbd.ttf", 24.0f, NULL, io.Fonts->GetGlyphRangesKorean());
	if (!casualFont)
		casualFont = koreanFont;

	ImGui_ImplGlfw_InitForOpenGL(mainWindow, true);
	ImGui_ImplOpenGL2_Init();
	io.FontGlobalScale = uiScale;

	glViewport(0, 0, width, height);
	ApplyProjection(currentZoom, currentPanY, 0.0f, 0.0f);

	game.Init();
	PlayBackgroundMusic(Assets::GetBackgroundMusicPath());

	while (!glfwWindowShouldClose(mainWindow))
	{
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		ImGui_ImplOpenGL2_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();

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
		UpdateSounds();
		UpdateBackgroundMusic();

		const FrameEvents& events = game.GetFrameEvents();
		if (events.dropped)
			PlaySoundEffect(Assets::GetDropSoundPath());
		if (events.gameOverNewlyTriggered)
			PlaySoundEffect(Assets::GetGameOverSoundPath());

		for (size_t i = 0; i < events.impactSoundEvents.size(); ++i)
		{
			const SoundImpactEvent& e = events.impactSoundEvents[i];
			SoundHandle handle = PlaySoundEffect(Assets::GetCharacterImpactSoundPath(e.kind), true);
			e.character->SetSoundHandle(handle);
		}
		for (size_t i = 0; i < events.stoppedSoundCharacters.size(); ++i)
			StopSoundEffect(events.stoppedSoundCharacters[i]->GetSoundHandle());

		float targetZoom = Clamp(kBaseZoom + game.GetHeightScore() * kZoomPerHeight, kBaseZoom, kMaxZoom);
		float targetPanY = kBasePanY + game.GetHeightScore() * kPanPerHeight;
		float lerpFactor = 1.0f - expf(-kCameraLerpSpeed * timeStep);
		currentZoom += (targetZoom - currentZoom) * lerpFactor;
		currentPanY += (targetPanY - currentPanY) * lerpFactor;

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
		DrawGustEffect(game.GetGustAmount(), game.GetGustDirection());
		if (season == Season_Autumn)
			DrawAutumnWindEffect(gustEffectPhase, Assets::GetAutumnLeafTexture());
		if (game.IsSnowing())
			DrawSnowEffect(gustEffectPhase);

		const Texture& platformTex = Assets::GetPlatformTexture(season);
		for (int i = 0; i < game.GetPlatformBodyCount(); ++i)
		{
			Body* platformBody = game.GetPlatformBodies() + i;
			if (platformTex.valid)
			{
				DrawPlatformSprite(platformBody, platformTex);
				if (showCollisionDebug)
					DrawBody(platformBody);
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

			const Texture* charTex = &Assets::GetCharacterTexture(c->GetKind());
			if (c->IsShowingImpactPose())
			{
				const Texture& impactTex = Assets::GetCharacterImpactTexture(c->GetKind());
				if (impactTex.valid)
					charTex = &impactTex;
			}

			if (charTex->valid)
			{
				DrawSprite(c->GetBody(), *charTex, c->GetSquashScale(), 1.0f);
				if (showCollisionDebug)
					DrawBody(c->GetBody());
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
