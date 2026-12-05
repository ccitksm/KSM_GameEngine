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

struct Body;	// Body.h에 정의, 여기선 전방 선언만

// 접촉점이 도형의 어느 변·꼭짓점에서 생겼는지 식별하는 식별자 쌍, warm starting(이전 임펄스 재사용)에 사용
union FeaturePair
{
	struct Edges
	{
		char inEdge1;	// 기준 도형 쪽에서 이 접촉점이 들어오는 변 번호
		char outEdge1;	// 기준 도형 쪽에서 이 접촉점이 나가는 변 번호
		char inEdge2;	// 상대 도형 쪽에서 들어오는 변 번호
		char outEdge2;	// 상대 도형 쪽에서 나가는 변 번호
	} e;
	int value;	// e 전체를 정수 하나로 묶어서 빠르게 비교하기 위한 값
};

// 접촉점 하나의 상태, Collide()가 채우고 Arbiter가 매 스텝 이 값으로 임펄스 계산
struct Contact
{
	Contact() : Pn(0.0f), Pt(0.0f), Pnb(0.0f) {}

	Vec2 position;	// 접촉점의 월드 좌표
	Vec2 normal;	// 접촉면의 법선(A->B 방향)
	Vec2 r1, r2;	// 각 바디 질량중심에서 접촉점까지의 벡터(토크 계산용)
	float separation;	// 침투 깊이(음수면 겹침, 0 이상이면 안 닿음)
	float Pn;	// accumulated normal impulse
	float Pt;	// accumulated tangent impulse
	float Pnb;	// accumulated normal impulse for position bias
	float massNormal, massTangent;	// 접촉 방향/마찰 방향으로의 유효 질량(미리 계산해 재사용)
	float bias;	// 침투 보정(위치 교정)에 쓰는 속도 바이어스
	FeaturePair feature;	// 이 접촉점이 도형의 어느 변/꼭짓점인지
};

// 바디 쌍이 아니라 도형 쌍 단위 키, shape1/shape2로 같은 바디의 다른 도형 쌍을 구분
struct ArbiterKey
{
	// b1<b2 순서로 정렬해 저장, (A,B)와 (B,A)가 같은 키가 됨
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

	Body* body1;	// 정렬 후 더 작은 포인터 쪽 바디
	int shape1;		// body1에서 충돌에 관여한 도형 번호(Body::shapes 인덱스)
	Body* body2;	// 정렬 후 더 큰 포인터 쪽 바디
	int shape2;		// body2에서 충돌에 관여한 도형 번호
};

// "도형 쌍 하나"의 충돌 중재자, PreStep으로 준비 후 ApplyImpulse로 속도 변경
struct Arbiter
{
	enum {MAX_POINTS = 2};	// 볼록 도형 두 개가 맞닿을 때 접촉점은 최대 2개면 충분

	// b1,s1 / b2,s2 중 어느 쪽이 body1/body2가 될지는 생성자 내부에서 정렬됨
	Arbiter(Body* b1, int s1, Body* b2, int s2);

	// 이전 프레임 접촉점과 새 접촉점을 feature로 매칭해 임펄스 이어받음(warm starting)
	void Update(Contact* contacts, int numContacts);

	// 매 스텝 시작 시 1회: 유효 질량·바이어스 계산 + (옵션) 이전 임펄스 선적용
	void PreStep(float inv_dt);
	// 반복 솔버 1회: 접촉 법선·마찰 방향으로 실제 임펄스를 적용해 속도 변경
	void ApplyImpulse();

	Contact contacts[MAX_POINTS];	// 이 도형 쌍의 접촉점들
	int numContacts;				// 실제로 쓰이는 접촉점 개수(0~2)

	Body* body1;
	int shape1;
	Body* body2;
	int shape2;

	// Combined friction
	float friction;	// 두 바디 friction의 기하평균, 접촉 생성 시 1회만 계산됨(윤활 스킬 함정)
};

// This is used by std::map
// body1 -> shape1 -> body2 -> shape2 순으로 사전식 비교, map의 키 정렬/탐색 기준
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

// bodyA의 shapeIndexA번 도형과 bodyB의 shapeIndexB번 도형의 충돌 계산, contacts에 채우고 접촉점 개수 반환(도형 타입별 공식 분기는 src/Collide.cpp)
int Collide(Contact* contacts, Body* bodyA, int shapeIndexA, Body* bodyB, int shapeIndexB);

#endif
