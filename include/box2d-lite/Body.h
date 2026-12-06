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
	Shape_Polygon
};

struct Shape
{
	static const int kMaxPolyVerts = 16;
	// 원래는 사각형(Box)뿐이었고, 이번에 Circle · Triangle · Polygon 을 추가함
	ShapeType type;
	Vec2 centroid;
	float radius;    // Circle 전용
	int vertexCount; // Circle 은 0
	Vec2 vertices[kMaxPolyVerts];
	Vec2 normals[kMaxPolyVerts];
};

struct Body
{
	static const int kMaxShapes = 8;

	Body();

	void Set(const Vec2& w, float m);
	void SetCircle(float r, float m);
	void SetTriangle(const Vec2& v0, const Vec2& v1, const Vec2& v2, float m);

	void BeginCompose();
	void AddBoxShape(const Vec2& localPos, float localAngle, const Vec2& dims);
	void AddCircleShape(const Vec2& localPos, float radius);
	void AddTriangleShape(const Vec2& v0, const Vec2& v1, const Vec2& v2);
	void AddPolygonShape(const Vec2* verts, int count);
	void EndCompose(float totalMass);

	void AddForce(const Vec2& f)
	{
		force += f;
	}

	Vec2 position;
	float rotation;

	Vec2 velocity;
	float angularVelocity;

	Vec2 force;
	float torque;

	Vec2 width;

	Vec2 imageOrigin;

	float gravityScale;

	float friction;
	float mass, invMass;
	float I, invI;

	int shapeCount;
	Shape shapes[kMaxShapes];
};

#endif
