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

#include "box2d-lite/Arbiter.h"
#include "box2d-lite/Body.h"

enum EdgeNumbers
{
	NO_EDGE = 0,
	EDGE1,
	EDGE2,
	EDGE3,
	EDGE4
};

struct ClipVertex
{
	ClipVertex() { fp.value = 0; }
	Vec2 v;
	FeaturePair fp;
};

static void Flip(FeaturePair& fp)
{
	Swap(fp.e.inEdge1, fp.e.inEdge2);
	Swap(fp.e.outEdge1, fp.e.outEdge2);
}

static int ClipSegmentToLine(ClipVertex vOut[2], ClipVertex vIn[2],
					  const Vec2& normal, float offset, char clipEdge)
{
	// Start with no output points
	int numOut = 0;

	// Calculate the distance of end points to the line
	float distance0 = Dot(normal, vIn[0].v) - offset;
	float distance1 = Dot(normal, vIn[1].v) - offset;

	// If the points are behind the plane
	if (distance0 <= 0.0f) vOut[numOut++] = vIn[0];
	if (distance1 <= 0.0f) vOut[numOut++] = vIn[1];

	// If the points are on different sides of the plane
	if (distance0 * distance1 < 0.0f)
	{
		// Find intersection point of edge and plane
		float interp = distance0 / (distance0 - distance1);
		vOut[numOut].v = vIn[0].v + interp * (vIn[1].v - vIn[0].v);
		if (distance0 > 0.0f)
		{
			vOut[numOut].fp = vIn[0].fp;
			vOut[numOut].fp.e.inEdge1 = clipEdge;
			vOut[numOut].fp.e.inEdge2 = NO_EDGE;
		}
		else
		{
			vOut[numOut].fp = vIn[1].fp;
			vOut[numOut].fp.e.outEdge1 = clipEdge;
			vOut[numOut].fp.e.outEdge2 = NO_EDGE;
		}
		++numOut;
	}

	return numOut;
}

// SAT 분리축 탐색, shape1 기준 가장 덜 겹치는 면
static float FindMaxSeparation(int* edgeIndex,
	const Body* bodyA, const Shape& shapeA,
	const Body* bodyB, const Shape& shapeB)
{
	int count1 = shapeA.vertexCount;
	int count2 = shapeB.vertexCount;

	Mat22 xf1(bodyA->rotation);
	Mat22 xf2(bodyB->rotation);

	float bestSeparation = -FLT_MAX;
	int bestIndex = 0;

	for (int i = 0; i < count1; ++i)
	{
		Vec2 nWorld = xf1 * shapeA.normals[i];
		Vec2 v1World = bodyA->position + xf1 * shapeA.vertices[i];

		float si = FLT_MAX;
		for (int j = 0; j < count2; ++j)
		{
			Vec2 v2World = bodyB->position + xf2 * shapeB.vertices[j];
			float sij = Dot(nWorld, v2World - v1World);
			if (sij < si)
				si = sij;
		}

		if (si > bestSeparation)
		{
			bestSeparation = si;
			bestIndex = i;
		}
	}

	*edgeIndex = bestIndex;
	return bestSeparation;
}

// shape1의 edge1과 가장 반대 방향인 shape2의 변
static void FindIncidentEdge(ClipVertex c[2],
	const Body* body1, const Shape& shape1, int edge1,
	const Body* body2, const Shape& shape2)
{
	int count2 = shape2.vertexCount;

	Mat22 xf1(body1->rotation);
	Mat22 xf2(body2->rotation);
	Mat22 xf2T = xf2.Transpose();

	Vec2 normal1 = xf2T * (xf1 * shape1.normals[edge1]);

	int index = 0;
	float minDot = FLT_MAX;
	for (int i = 0; i < count2; ++i)
	{
		float dot = Dot(normal1, shape2.normals[i]);
		if (dot < minDot)
		{
			minDot = dot;
			index = i;
		}
	}

	int i1 = index;
	int i2 = (i1 + 1 < count2) ? i1 + 1 : 0;

	c[0].v = body2->position + xf2 * shape2.vertices[i1];
	c[0].fp.e.inEdge2 = (char)(i1 + 1);
	c[0].fp.e.outEdge2 = (char)(i1 + 1);

	c[1].v = body2->position + xf2 * shape2.vertices[i2];
	c[1].fp.e.inEdge2 = (char)(i2 + 1);
	c[1].fp.e.outEdge2 = (char)(i2 + 1);
}

// 폴리곤 SAT, 변 개수는 Shape::vertexCount로 가변 처리
static int CollidePolygons(Contact* contacts,
	Body* bodyA, const Shape& shapeA,
	Body* bodyB, const Shape& shapeB)
{
	int edgeA;
	float separationA = FindMaxSeparation(&edgeA, bodyA, shapeA, bodyB, shapeB);

	int edgeB;
	float separationB = FindMaxSeparation(&edgeB, bodyB, shapeB, bodyA, shapeA);

	if (separationA > 0.0f || separationB > 0.0f)
		return 0;

	const Body* body1;
	const Shape* shape1;
	const Body* body2;
	const Shape* shape2;
	int edge1;
	bool flip;

	const float k_relativeTol = 0.98f;
	const float k_absoluteTol = 0.001f;

	if (separationB > k_relativeTol * separationA + k_absoluteTol)
	{
		body1 = bodyB; shape1 = &shapeB;
		body2 = bodyA; shape2 = &shapeA;
		edge1 = edgeB;
		flip = true;
	}
	else
	{
		body1 = bodyA; shape1 = &shapeA;
		body2 = bodyB; shape2 = &shapeB;
		edge1 = edgeA;
		flip = false;
	}

	ClipVertex incidentEdge[2];
	FindIncidentEdge(incidentEdge, body1, *shape1, edge1, body2, *shape2);

	int count1 = shape1->vertexCount;
	Mat22 xf1(body1->rotation);

	int edge1Next = (edge1 + 1 < count1) ? edge1 + 1 : 0;
	Vec2 v11 = body1->position + xf1 * shape1->vertices[edge1];
	Vec2 v12 = body1->position + xf1 * shape1->vertices[edge1Next];

	Vec2 sideNormal = v12 - v11;
	sideNormal *= 1.0f / sideNormal.Length();

	Vec2 frontNormal = xf1 * shape1->normals[edge1];

	float frontOffset = Dot(frontNormal, v11);
	float negSideOffset = -Dot(sideNormal, v11);
	float posSideOffset = Dot(sideNormal, v12);

	// clip incident edge against the two side planes of the reference face
	ClipVertex clipPoints1[2];
	ClipVertex clipPoints2[2];
	int np;

	np = ClipSegmentToLine(clipPoints1, incidentEdge, -sideNormal, negSideOffset, (char)(edge1 + 1));
	if (np < 2)
		return 0;

	np = ClipSegmentToLine(clipPoints2, clipPoints1, sideNormal, posSideOffset, (char)(edge1Next + 1));
	if (np < 2)
		return 0;

	int numContacts = 0;
	for (int i = 0; i < 2; ++i)
	{
		float separation = Dot(frontNormal, clipPoints2[i].v) - frontOffset;

		if (separation <= 0.0f)
		{
			contacts[numContacts].separation = separation;
			contacts[numContacts].normal = flip ? -frontNormal : frontNormal;
			contacts[numContacts].position = clipPoints2[i].v - separation * frontNormal;
			contacts[numContacts].feature = clipPoints2[i].fp;
			if (flip)
				Flip(contacts[numContacts].feature);
			++numContacts;
		}
	}

	return numContacts;
}

// 원 vs 원, normal은 A -> B
static int CollideCircles(Contact* contacts,
	Body* bodyA, const Shape& shapeA,
	Body* bodyB, const Shape& shapeB)
{
	Vec2 centerA = bodyA->position + Mat22(bodyA->rotation) * shapeA.centroid;
	Vec2 centerB = bodyB->position + Mat22(bodyB->rotation) * shapeB.centroid;

	Vec2 d = centerB - centerA;
	float dist = d.Length();
	float rSum = shapeA.radius + shapeB.radius;

	if (dist >= rSum)
		return 0;

	Vec2 normal = dist > FLT_EPSILON ? (1.0f / dist) * d : Vec2(0.0f, 1.0f);

	contacts[0].normal = normal;
	contacts[0].separation = dist - rSum;
	contacts[0].position = centerA + shapeA.radius * normal;
	contacts[0].feature.value = 0;

	return 1;
}

// 폴리곤 vs 원, normal은 poly -> circle
static int CollidePolygonAndCircle(Contact* contacts,
	Body* polyBody, const Shape& polyShape,
	Body* circleBody, const Shape& circleShape)
{
	Mat22 xf(polyBody->rotation);
	Mat22 xfT = xf.Transpose();

	Vec2 circleCenter = circleBody->position + Mat22(circleBody->rotation) * circleShape.centroid;
	Vec2 center = xfT * (circleCenter - polyBody->position);

	int vertexCount = polyShape.vertexCount;
	int normalIndex = 0;
	float separation = -FLT_MAX;

	for (int i = 0; i < vertexCount; ++i)
	{
		float s = Dot(polyShape.normals[i], center - polyShape.vertices[i]);
		if (s > separation)
		{
			separation = s;
			normalIndex = i;
		}
	}

	float radius = circleShape.radius;
	if (separation > radius)
		return 0;

	int i1 = normalIndex;
	int i2 = (i1 + 1 < vertexCount) ? i1 + 1 : 0;
	Vec2 v1 = polyShape.vertices[i1];
	Vec2 v2 = polyShape.vertices[i2];

	Vec2 localNormal;
	float localSeparation;

	if (separation < 0.0f)
	{
		localNormal = polyShape.normals[normalIndex];
		localSeparation = separation - radius;
	}
	else
	{
		float u1 = Dot(center - v1, v2 - v1);
		float u2 = Dot(center - v2, v1 - v2);

		if (u1 <= 0.0f)
		{
			float d = (center - v1).Length();
			if (d > radius)
				return 0;
			localNormal = center - v1;
			localSeparation = d - radius;
		}
		else if (u2 <= 0.0f)
		{
			float d = (center - v2).Length();
			if (d > radius)
				return 0;
			localNormal = center - v2;
			localSeparation = d - radius;
		}
		else
		{
			localNormal = polyShape.normals[normalIndex];
			localSeparation = separation - radius;
		}
	}

	float len = localNormal.Length();
	localNormal = len > FLT_EPSILON ? (1.0f / len) * localNormal : Vec2(0.0f, 1.0f);

	Vec2 worldNormal = xf * localNormal;

	contacts[0].normal = worldNormal;
	contacts[0].separation = localSeparation;
	contacts[0].position = circleCenter - radius * worldNormal;
	contacts[0].feature.value = 0;

	return 1;
}

// normal은 A -> B
int Collide(Contact* contacts, Body* bodyA, int shapeIndexA, Body* bodyB, int shapeIndexB)
{
	const Shape& shapeA = bodyA->shapes[shapeIndexA];
	const Shape& shapeB = bodyB->shapes[shapeIndexB];

	bool circleA = shapeA.type == Shape_Circle;
	bool circleB = shapeB.type == Shape_Circle;

	if (circleA && circleB)
		return CollideCircles(contacts, bodyA, shapeA, bodyB, shapeB);

	if (circleA && !circleB)
	{
		int n = CollidePolygonAndCircle(contacts, bodyB, shapeB, bodyA, shapeA);
		for (int i = 0; i < n; ++i)
			contacts[i].normal = -contacts[i].normal;
		return n;
	}

	if (!circleA && circleB)
		return CollidePolygonAndCircle(contacts, bodyA, shapeA, bodyB, shapeB);

	return CollidePolygons(contacts, bodyA, shapeA, bodyB, shapeB);
}
