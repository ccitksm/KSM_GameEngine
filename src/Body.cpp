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

#include "box2d-lite/Body.h"

static void ComputeFaceNormals(Shape* s)
{
	for (int i = 0; i < s->vertexCount; ++i)
	{
		int next = (i + 1 < s->vertexCount) ? i + 1 : 0;
		Vec2 edge = s->vertices[next] - s->vertices[i];
		Vec2 n(edge.y, -edge.x);
		float len = n.Length();
		s->normals[i] = (1.0f / len) * n;
	}
}

static void ResetDynamics(Body* b)
{
	b->position.Set(0.0f, 0.0f);
	b->rotation = 0.0f;
	b->velocity.Set(0.0f, 0.0f);
	b->angularVelocity = 0.0f;
	b->force.Set(0.0f, 0.0f);
	b->torque = 0.0f;
	b->friction = 0.2f;
	b->gravityScale = 1.0f;
	b->imageOrigin.Set(0.0f, 0.0f);
}

Body::Body()
{
	ResetDynamics(this);

	width.Set(1.0f, 1.0f);
	mass = FLT_MAX;
	invMass = 0.0f;
	I = FLT_MAX;
	invI = 0.0f;

	shapeCount = 0;
}

void Body::Set(const Vec2& w, float m)
{
	ResetDynamics(this);

	width = w;
	mass = m;

	shapeCount = 1;
	Shape& s = shapes[0];
	s.type = Shape_Box;
	s.centroid.Set(0.0f, 0.0f);
	s.radius = 0.0f;
	s.vertexCount = 4;

	Vec2 h = 0.5f * w;
	s.vertices[0].Set( h.x, -h.y);
	s.vertices[1].Set( h.x,  h.y);
	s.vertices[2].Set(-h.x,  h.y);
	s.vertices[3].Set(-h.x, -h.y);
	ComputeFaceNormals(&s);

	if (mass < FLT_MAX)
	{
		invMass = 1.0f / mass;
		I = mass * (width.x * width.x + width.y * width.y) / 12.0f;
		invI = 1.0f / I;
	}
	else
	{
		invMass = 0.0f;
		I = FLT_MAX;
		invI = 0.0f;
	}
}

void Body::SetCircle(float r, float m)
{
	ResetDynamics(this);

	width.Set(2.0f * r, 2.0f * r);
	mass = m;

	shapeCount = 1;
	Shape& s = shapes[0];
	s.type = Shape_Circle;
	s.centroid.Set(0.0f, 0.0f);
	s.radius = r;
	s.vertexCount = 0;

	if (mass < FLT_MAX)
	{
		invMass = 1.0f / mass;
		I = 0.5f * mass * r * r;
		invI = 1.0f / I;
	}
	else
	{
		invMass = 0.0f;
		I = FLT_MAX;
		invI = 0.0f;
	}
}

static float TriangleInertia(float m, const Vec2& u, const Vec2& v)
{
	return m * (Dot(u, u) + Dot(v, v) - Dot(u, v)) / 18.0f;
}

static void PolygonAreaCentroidInertia(const Vec2* verts, int count, float* outArea, Vec2* outCentroid, float* outAreaInertia)
{
	Vec2 s(0.0f, 0.0f);
	for (int i = 0; i < count; ++i)
		s += verts[i];
	s *= 1.0f / (float)count;

	float area = 0.0f;
	Vec2 center(0.0f, 0.0f);
	float areaInertia = 0.0f;
	const float inv3 = 1.0f / 3.0f;

	for (int i = 0; i < count; ++i)
	{
		int next = (i + 1 < count) ? i + 1 : 0;
		Vec2 e1 = verts[i] - s;
		Vec2 e2 = verts[next] - s;

		float d = Cross(e1, e2);
		float triArea = 0.5f * d;
		area += triArea;

		center += (triArea * inv3) * (e1 + e2);

		float intx2 = e1.x * e1.x + e1.x * e2.x + e2.x * e2.x;
		float inty2 = e1.y * e1.y + e1.y * e2.y + e2.y * e2.y;
		areaInertia += (0.25f * inv3 * d) * (intx2 + inty2);
	}

	center *= 1.0f / area;

	*outArea = area;
	*outCentroid = center + s;
	*outAreaInertia = areaInertia - area * Dot(center, center);
}

void Body::SetTriangle(const Vec2& v0, const Vec2& v1, const Vec2& v2, float m)
{
	ResetDynamics(this);
	mass = m;

	shapeCount = 1;
	Shape& s = shapes[0];
	s.type = Shape_Triangle;
	s.radius = 0.0f;
	s.vertexCount = 3;

	Vec2 centroid = (1.0f / 3.0f) * (v0 + v1 + v2);
	s.centroid.Set(0.0f, 0.0f);

	Vec2 p0 = v0 - centroid;
	Vec2 p1 = v1 - centroid;
	Vec2 p2 = v2 - centroid;

	if (Cross(p1 - p0, p2 - p0) < 0.0f)
		Swap(p1, p2);

	s.vertices[0] = p0;
	s.vertices[1] = p1;
	s.vertices[2] = p2;
	ComputeFaceNormals(&s);

	Vec2 lo(Min(Min(p0.x, p1.x), p2.x), Min(Min(p0.y, p1.y), p2.y));
	Vec2 hi(Max(Max(p0.x, p1.x), p2.x), Max(Max(p0.y, p1.y), p2.y));
	width = hi - lo;

	if (mass < FLT_MAX)
	{
		invMass = 1.0f / mass;
		I = TriangleInertia(mass, p1 - p0, p2 - p0);
		invI = 1.0f / I;
	}
	else
	{
		invMass = 0.0f;
		I = FLT_MAX;
		invI = 0.0f;
	}
}

void Body::BeginCompose()
{
	ResetDynamics(this);
	shapeCount = 0;
}

void Body::AddBoxShape(const Vec2& localPos, float localAngle, const Vec2& dims)
{
	if (shapeCount >= kMaxShapes)
		return;

	Shape& s = shapes[shapeCount++];
	s.type = Shape_Box;
	s.centroid = localPos;
	s.radius = 0.0f;
	s.vertexCount = 4;

	Vec2 h = 0.5f * dims;
	Vec2 raw[4] = { Vec2(h.x, -h.y), Vec2(h.x, h.y), Vec2(-h.x, h.y), Vec2(-h.x, -h.y) };

	Mat22 R(localAngle);
	for (int i = 0; i < 4; ++i)
		s.vertices[i] = localPos + R * raw[i];

	ComputeFaceNormals(&s);
}

void Body::AddCircleShape(const Vec2& localPos, float radius)
{
	if (shapeCount >= kMaxShapes)
		return;

	Shape& s = shapes[shapeCount++];
	s.type = Shape_Circle;
	s.centroid = localPos;
	s.radius = radius;
	s.vertexCount = 0;
}

void Body::AddTriangleShape(const Vec2& v0, const Vec2& v1, const Vec2& v2)
{
	if (shapeCount >= kMaxShapes)
		return;

	Shape& s = shapes[shapeCount++];
	s.type = Shape_Triangle;
	s.radius = 0.0f;
	s.vertexCount = 3;

	s.centroid = (1.0f / 3.0f) * (v0 + v1 + v2);

	Vec2 p0 = v0, p1 = v1, p2 = v2;
	if (Cross(p1 - p0, p2 - p0) < 0.0f)
		Swap(p1, p2);

	s.vertices[0] = p0;
	s.vertices[1] = p1;
	s.vertices[2] = p2;
	ComputeFaceNormals(&s);
}

void Body::AddPolygonShape(const Vec2* verts, int count)
{
	if (shapeCount >= kMaxShapes)
		return;

	if (count < 3)
		return;
	if (count > Shape::kMaxPolyVerts)
		count = Shape::kMaxPolyVerts;

	Shape& s = shapes[shapeCount++];
	s.type = Shape_Polygon;
	s.radius = 0.0f;
	s.vertexCount = count;

	float signedArea2 = 0.0f;
	for (int i = 0; i < count; ++i)
	{
		int next = (i + 1 < count) ? i + 1 : 0;
		signedArea2 += Cross(verts[i], verts[next]);
	}

	if (signedArea2 < 0.0f)
	{
		for (int i = 0; i < count; ++i)
			s.vertices[i] = verts[count - 1 - i];
	}
	else
	{
		for (int i = 0; i < count; ++i)
			s.vertices[i] = verts[i];
	}

	float area;
	Vec2 centroid;
	float areaInertia;
	PolygonAreaCentroidInertia(s.vertices, count, &area, &centroid, &areaInertia);
	s.centroid = centroid;

	ComputeFaceNormals(&s);
}

void Body::EndCompose(float totalMass)
{
	float areas[kMaxShapes];
	float totalArea = 0.0f;

	for (int i = 0; i < shapeCount; ++i)
	{
		const Shape& s = shapes[i];
		float area;

		if (s.type == Shape_Circle)
			area = k_pi * s.radius * s.radius;
		else if (s.type == Shape_Triangle)
		{
			Vec2 d1 = s.vertices[1] - s.vertices[0];
			Vec2 d2 = s.vertices[2] - s.vertices[0];
			area = 0.5f * Abs(Cross(d1, d2));
		}
		else if (s.type == Shape_Polygon)
		{
			float areaVal, areaInertiaVal;
			Vec2 centroidVal;
			PolygonAreaCentroidInertia(s.vertices, s.vertexCount, &areaVal, &centroidVal, &areaInertiaVal);
			area = Abs(areaVal);
		}
		else
		{
			Vec2 d1 = s.vertices[1] - s.vertices[0];
			Vec2 d2 = s.vertices[2] - s.vertices[1];
			area = d1.Length() * d2.Length();
		}

		areas[i] = area;
		totalArea += area;
	}

	Vec2 com(0.0f, 0.0f);
	float shapeMasses[kMaxShapes];
	// 각 도형이 차지한 면적 비율대로 질량을 나눠 갖고, 그 질량으로 가중 평균한 위치가 전체 무게중심
	for (int i = 0; i < shapeCount; ++i)
	{
		shapeMasses[i] = totalMass * (areas[i] / totalArea);
		com += shapeMasses[i] * shapes[i].centroid;
	}
	com *= 1.0f / totalMass;

	imageOrigin = -1.0f * com;

	for (int i = 0; i < shapeCount; ++i)
	{
		Shape& s = shapes[i];
		s.centroid -= com;

		for (int v = 0; v < s.vertexCount; ++v)
			s.vertices[v] -= com;
	}

	float totalI = 0.0f;

	for (int i = 0; i < shapeCount; ++i)
	{
		const Shape& s = shapes[i];
		float m = shapeMasses[i];
		float dSq = Dot(s.centroid, s.centroid);
		float iOwn;

		if (s.type == Shape_Circle)
		{
			iOwn = 0.5f * m * s.radius * s.radius;
		}
		else if (s.type == Shape_Triangle)
		{
			iOwn = TriangleInertia(m, s.vertices[1] - s.vertices[0], s.vertices[2] - s.vertices[0]);
		}
		else if (s.type == Shape_Polygon)
		{
			float areaVal, areaInertiaVal;
			Vec2 centroidVal;
			PolygonAreaCentroidInertia(s.vertices, s.vertexCount, &areaVal, &centroidVal, &areaInertiaVal);
			iOwn = m * (areaInertiaVal / areaVal);
		}
		else
		{
			Vec2 d1 = s.vertices[1] - s.vertices[0];
			Vec2 d2 = s.vertices[2] - s.vertices[1];
			float bw = d1.Length();
			float bh = d2.Length();
			iOwn = m * (bw * bw + bh * bh) / 12.0f;
		}

		totalI += iOwn + m * dSq;
	}

	mass = totalMass;

	if (mass < FLT_MAX)
	{
		invMass = 1.0f / mass;
		I = totalI;
		invI = 1.0f / I;
	}
	else
	{
		invMass = 0.0f;
		I = FLT_MAX;
		invI = 0.0f;
	}

	Vec2 lo( FLT_MAX,  FLT_MAX);
	Vec2 hi(-FLT_MAX, -FLT_MAX);

	for (int i = 0; i < shapeCount; ++i)
	{
		const Shape& s = shapes[i];

		if (s.type == Shape_Circle)
		{
			lo.x = Min(lo.x, s.centroid.x - s.radius);
			lo.y = Min(lo.y, s.centroid.y - s.radius);
			hi.x = Max(hi.x, s.centroid.x + s.radius);
			hi.y = Max(hi.y, s.centroid.y + s.radius);
		}
		else
		{
			for (int v = 0; v < s.vertexCount; ++v)
			{
				lo.x = Min(lo.x, s.vertices[v].x);
				lo.y = Min(lo.y, s.vertices[v].y);
				hi.x = Max(hi.x, s.vertices[v].x);
				hi.y = Max(hi.y, s.vertices[v].y);
			}
		}
	}

	width = hi - lo;
}
