#include "Texture.h"

#include "glad/glad.h"
#include "Image.h"

Texture LoadTexture(const char* path)
{
	Texture tex;

	ImageData img;
	if (!LoadImageRGBA(path, img))
		return tex;

	glGenTextures(1, &tex.glId);
	glBindTexture(GL_TEXTURE_2D, tex.glId);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.width, img.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.pixels);
	glBindTexture(GL_TEXTURE_2D, 0);

	tex.width = img.width;
	tex.height = img.height;
	tex.valid = true;

	FreeImage(img);
	return tex;
}
