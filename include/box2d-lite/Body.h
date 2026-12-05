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

#ifndef BODY_H
#define BODY_H

#include "MathUtils.h"

enum ShapeType
{
	Shape_Box,
	Shape_Circle,
	Shape_Triangle,
	Shape_Polygon		// 임의 개수(<=kMaxPolyVerts)의 볼록 다각형, 이미지 실루엣 근사용
};

// Body 로컬 좌표계(질량중심 원점) 기준 도형
struct Shape
{
	static const int kMaxPolyVerts = 16;

	ShapeType type;
	Vec2 centroid;					// 도형 자신의 중심, Body 질량중심 기준
	float radius;					// Circle만 사용
	int vertexCount;				// Box:4, Triangle:3, Circle:0
	Vec2 vertices[kMaxPolyVerts];	// CCW
	Vec2 normals[kMaxPolyVerts];	// vertices[i]->vertices[i+1] 변의 바깥 법선
};

struct Body
{
	static const int kMaxShapes = 8;

	Body();

	void Set(const Vec2& w, float m);			// 사각형
	void SetCircle(float r, float m);			// 원
	void SetTriangle(const Vec2& v0, const Vec2& v1, const Vec2& v2, float m);	// 삼각형

	// 순서: BeginCompose -> AddXShape* -> EndCompose
	void BeginCompose();	// 도형 구성 시작, shapeCount 초기화
	void AddBoxShape(const Vec2& localPos, float localAngle, const Vec2& dims);	// 사각형 추가
	void AddCircleShape(const Vec2& localPos, float radius);	// 원 추가
	void AddTriangleShape(const Vec2& v0, const Vec2& v1, const Vec2& v2);	// 삼각형 추가
	void AddPolygonShape(const Vec2* verts, int count);	// 임의 볼록다각형 추가(이미지 실루엣 등)
	void EndCompose(float totalMass);	// 질량중심·관성 합산, mass 확정

	void AddForce(const Vec2& f)
	{
		force += f;
	}

	Vec2 position;	// 질량중심
	float rotation;

	Vec2 velocity;
	float angularVelocity;

	Vec2 force;
	float torque;

	Vec2 width;	// 바운딩 크기 참고치, 충돌은 shapes[]로 함

	// EndCompose에서 도형들을 질량중심(com) 기준으로 재배치하면서, 도형을 쌓을 때 기준으로 삼았던
	// "원점(0,0)"은 position에서 이 벡터만큼 회전시켜 더한 지점으로 밀려난다(=-com).
	// 스프라이트는 이미지 중심을 이 지점에 그려야 손으로 맞춘 충돌 도형과 정확히 겹친다(안 그러면
	// 비대칭하게 도형을 배치한 캐릭터일수록 그림과 충돌이 어긋나 보인다).
	Vec2 imageOrigin;

	float gravityScale;	// 이 바디가 받는 중력의 배율(기본 1.0) - 캐릭터별로 낙하감을 다르게 주는 용도

	float friction;
	float mass, invMass;
	float I, invI;

	int shapeCount;
	Shape shapes[kMaxShapes];
};

#endif
