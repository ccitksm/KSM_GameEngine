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
}

static void glfwErrorCallback(int error, const char* description)
{
	printf("GLFW error %d: %s\n", error, description);
}

static void DrawText(int x, int y, const char* string)
{
	ImVec2 p;
	p.x = float(x);
	p.y = float(y);
	ImGui::Begin("Overlay", NULL, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar);
	ImGui::SetCursorPos(p);
	ImGui::TextColored(ImColor(230, 153, 153, 255), "%s", string);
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
static void DrawSprite(Body* body, const Texture& tex, const Vec2& squash)
{
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, tex.glId);
	glColor3f(1.0f, 1.0f, 1.0f);

	Mat22 R(body->rotation);
	Vec2 h = 0.5f * body->width;
	h.x *= squash.x;
	h.y *= squash.y;

	Vec2 v0 = body->position + R * Vec2(-h.x, -h.y);
	Vec2 v1 = body->position + R * Vec2( h.x, -h.y);
	Vec2 v2 = body->position + R * Vec2( h.x,  h.y);
	Vec2 v3 = body->position + R * Vec2(-h.x,  h.y);

	glBegin(GL_QUADS);
	glTexCoord2f(0.0f, 1.0f); glVertex2f(v0.x, v0.y);
	glTexCoord2f(1.0f, 1.0f); glVertex2f(v1.x, v1.y);
	glTexCoord2f(1.0f, 0.0f); glVertex2f(v2.x, v2.y);
	glTexCoord2f(0.0f, 0.0f); glVertex2f(v3.x, v3.y);
	glEnd();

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

	const float hx = 120.0f;
	const float loY = -20.0f;
	const float hiY = 300.0f;

	glBegin(GL_QUADS);
	glTexCoord2f(0.0f, 1.0f); glVertex2f(-hx, loY);
	glTexCoord2f(1.0f, 1.0f); glVertex2f( hx, loY);
	glTexCoord2f(1.0f, 0.0f); glVertex2f( hx, hiY);
	glTexCoord2f(0.0f, 0.0f); glVertex2f(-hx, hiY);
	glEnd();

	glDisable(GL_TEXTURE_2D);
}

static void ApplyProjection(float zoomValue, float panYValue, float shakeX, float shakeY)
{
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();

	float aspect = float(width) / float(height);
	if (width >= height)
	{
		glOrtho(-zoomValue * aspect + shakeX, zoomValue * aspect + shakeX,
			-zoomValue + panYValue + shakeY, zoomValue + panYValue + shakeY, -1.0, 1.0);
	}
	else
	{
		glOrtho(-zoomValue + shakeX, zoomValue + shakeX,
			-zoomValue / aspect + panYValue + shakeY, zoomValue / aspect + panYValue + shakeY, -1.0, 1.0);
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

	case GLFW_KEY_R:
		game.Init();
		break;

	case GLFW_KEY_1:
		game.LoadStage(0);
		break;

	case GLFW_KEY_2:
		game.LoadStage(1);
		break;

	case GLFW_KEY_3:
		game.LoadStage(2);
		break;

	case GLFW_KEY_4:
		game.LoadStage(3);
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

	mainWindow = glfwCreateWindow(width, height, "Drop Box", NULL, NULL);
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
	ImGui_ImplGlfw_InitForOpenGL(mainWindow, true);
	ImGui_ImplOpenGL2_Init();
	ImGuiIO& io = ImGui::GetIO();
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

		DrawText(5, 5, "Drop Box");
		DrawText(5, 35, "Keys: Left/Right Move, Q/E Rotate, Space Drop, 1-4 Stage, R Restart, Esc Quit");

		char stageBuffer[64];
		sprintf(stageBuffer, "Stage %d: %s", game.GetStageIndex() + 1, game.GetStageName());
		DrawText(5, 65, stageBuffer);

		char heightBuffer[64];
		sprintf(heightBuffer, "Height: %.2f", game.GetHeightScore());
		DrawText(5, 95, heightBuffer);

		if (game.IsGameOver())
			DrawText(5, 125, "Game Over! Press R to restart.");

		game.Update(timeStep, PollGameInput(mainWindow));

		const FrameEvents& events = game.GetFrameEvents();
		if (events.dropped)
			PlaySoundEffect(Assets::GetDropSoundPath());
		if (events.settled)
			PlaySoundEffect(Assets::GetLandSoundPath());
		if (events.gameOverNewlyTriggered)
			PlaySoundEffect(Assets::GetGameOverSoundPath());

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

		DrawBackground(Assets::GetBackgroundTexture());

		const Texture& platformTex = Assets::GetPlatformTexture();
		for (int i = 0; i < game.GetPlatformBodyCount(); ++i)
		{
			Body* platformBody = game.GetPlatformBodies() + i;
			if (platformTex.valid)
				DrawSprite(platformBody, platformTex, Vec2(1.0f, 1.0f));
			else
				DrawBody(platformBody);
		}

		const std::vector<Character*>& characters = game.GetCharacters();
		for (size_t i = 0; i < characters.size(); ++i)
		{
			Character* c = characters[i];
			const Texture& charTex = Assets::GetCharacterTexture(c->GetKind());
			if (charTex.valid)
				DrawSprite(c->GetBody(), charTex, c->GetSquashScale());
			else
				DrawBody(c->GetBody());
		}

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
