/*
* Copyright (c) 2006-2009 Erin Catto http://www.gphysics.com
*
* Permission to use, copy, modify, distribute and sell this software
* and its documentation for any purpose is hereby granted without fee,
* provided that the above copyright notice appear in all copies.
* Erin Catto makes no representations about the suitability
* of this software for any purpose.
* It is provided "as is" without express or implied warranty.
*/

#ifndef ARBITER_H
#define ARBITER_H

#include "MathUtils.h"

struct Body;

union FeaturePair
{
	struct Edges
	{
		char inEdge1;
		char outEdge1;
		char inEdge2;
		char outEdge2;
	} e;
	int value;
};

struct Contact
{
	Contact() : Pn(0.0f), Pt(0.0f), Pnb(0.0f) {}

	Vec2 position;
	Vec2 normal;
	Vec2 r1, r2;
	float separation;
	float Pn;
	float Pt;
	float Pnb;
	float massNormal, massTangent;
	float bias;
	FeaturePair feature;
};

struct ArbiterKey
{
	ArbiterKey(Body* b1, int s1, Body* b2, int s2)
	{
		if (b1 < b2)
		{
			body1 = b1; shape1 = s1;
			body2 = b2; shape2 = s2;
		}
		else
		{
			body1 = b2; shape1 = s2;
			body2 = b1; shape2 = s1;
		}
	}

	Body* body1;
	int shape1;
	Body* body2;
	int shape2;
};

struct Arbiter
{
	enum {MAX_POINTS = 2};

	Arbiter(Body* b1, int s1, Body* b2, int s2);

	void Update(Contact* contacts, int numContacts);

	void PreStep(float inv_dt);
	void ApplyImpulse();

	Contact contacts[MAX_POINTS];
	int numContacts;

	Body* body1;
	int shape1;
	Body* body2;
	int shape2;

	float friction;
};

inline bool operator < (const ArbiterKey& a1, const ArbiterKey& a2)
{
	if (a1.body1 != a2.body1)
		return a1.body1 < a2.body1;

	if (a1.shape1 != a2.shape1)
		return a1.shape1 < a2.shape1;

	if (a1.body2 != a2.body2)
		return a1.body2 < a2.body2;

	return a1.shape2 < a2.shape2;
}

int Collide(Contact* contacts, Body* bodyA, int shapeIndexA, Body* bodyB, int shapeIndexB);

#endif
