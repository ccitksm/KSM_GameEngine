#include "CollisionFit.h"

#include <algorithm>

namespace
{
	bool IsOpaque(const ImageData& img, int x, int y, int alphaThreshold)
	{
		if (x < 0 || y < 0 || x >= img.width || y >= img.height)
			return false;

		const unsigned char* p = img.pixels + (size_t)(y * img.width + x) * 4;
		return p[3] >= alphaThreshold;
	}

	bool CompareByX(const Vec2& a, const Vec2& b)
	{
		return a.x < b.x || (a.x == b.x && a.y < b.y);
	}

	float Cross2(const Vec2& o, const Vec2& a, const Vec2& b)
	{
		return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
	}

	// Andrew's monotone chain, 입력 순서는 상관없음(내부에서 x 기준 정렬)
	std::vector<Vec2> ConvexHull(std::vector<Vec2> points)
	{
		int n = (int)points.size();
		if (n < 3)
			return points;

		std::sort(points.begin(), points.end(), CompareByX);

		std::vector<Vec2> hull(2 * n);
		int k = 0;

		for (int i = 0; i < n; ++i)
		{
			while (k >= 2 && Cross2(hull[k - 2], hull[k - 1], points[i]) <= 0.0f)
				--k;
			hull[k++] = points[i];
		}

		int lower = k + 1;
		for (int i = n - 2; i >= 0; --i)
		{
			while (k >= lower && Cross2(hull[k - 2], hull[k - 1], points[i]) <= 0.0f)
				--k;
			hull[k++] = points[i];
		}

		hull.resize(k - 1);
		return hull;
	}

	// 꼭짓점을 하나 지웠을 때 없어지는 삼각형 면적이 가장 작은 꼭짓점부터 제거.
	// 이미 볼록다각형이므로 이웃끼리 직선으로 이어도 여전히 볼록(실루엣보다 살짝 안쪽으로만 근사됨).
	void SimplifyConvexPolygon(std::vector<Vec2>& poly, int maxVerts)
	{
		while ((int)poly.size() > maxVerts)
		{
			int n = (int)poly.size();
			int worstIndex = 0;
			float worstArea = FLT_MAX;

			for (int i = 0; i < n; ++i)
			{
				int prev = (i - 1 + n) % n;
				int next = (i + 1) % n;
				float area = Abs(Cross(poly[i] - poly[prev], poly[next] - poly[prev]));
				if (area < worstArea)
				{
					worstArea = area;
					worstIndex = i;
				}
			}

			poly.erase(poly.begin() + worstIndex);
		}
	}
}

bool BuildConvexHullFromAlpha(const ImageData& img, int alphaThreshold, int maxVerts,
	float targetWorldHeight, std::vector<Vec2>& outVerts, Vec2& outWorldSize)
{
	outVerts.clear();

	if (!img.IsValid() || img.width <= 0 || img.height <= 0)
		return false;

	std::vector<Vec2> points;
	points.reserve(256);

	for (int y = 0; y < img.height; ++y)
	{
		for (int x = 0; x < img.width; ++x)
		{
			if (!IsOpaque(img, x, y, alphaThreshold))
				continue;

			// 경계 픽셀만 모아서 볼록껍질 계산량을 줄임(내부 픽셀은 껍질에 기여 못함)
			bool isBoundary =
				!IsOpaque(img, x - 1, y, alphaThreshold) ||
				!IsOpaque(img, x + 1, y, alphaThreshold) ||
				!IsOpaque(img, x, y - 1, alphaThreshold) ||
				!IsOpaque(img, x, y + 1, alphaThreshold);

			if (isBoundary)
				points.push_back(Vec2((float)x, (float)y));
		}
	}

	if (points.size() < 3)
		return false;

	std::vector<Vec2> hull = ConvexHull(points);
	if (hull.size() < 3)
		return false;

	if ((int)hull.size() > maxVerts)
		SimplifyConvexPolygon(hull, maxVerts);

	float scale = targetWorldHeight / (float)img.height;
	float cx = 0.5f * (float)img.width;
	float cy = 0.5f * (float)img.height;

	outVerts.resize(hull.size());
	for (size_t i = 0; i < hull.size(); ++i)
	{
		float localX = (hull[i].x - cx) * scale;
		float localY = (cy - hull[i].y) * scale;	// 픽셀 y-down -> 월드 y-up
		outVerts[i] = Vec2(localX, localY);
	}

	outWorldSize = Vec2((float)img.width * scale, (float)img.height * scale);
	return true;
}
