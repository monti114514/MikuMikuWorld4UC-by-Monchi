#pragma once
#include <string>
#include <vector>
#include "Sprite.h"
#include "../File.h"
#include <glad/glad.h>

namespace MikuMikuWorld
{
	struct NoteSkinTexture;

	enum class WrapMode
	{
		Clamp,
		Repeat
	};

	enum class TextureFilterMode
	{
		Linear = GL_LINEAR,
		Nearest = GL_NEAREST,
		LinearMipMapLinear = GL_LINEAR_MIPMAP_LINEAR,
		LinearMipMapNearest = GL_LINEAR_MIPMAP_NEAREST,
		NearestMipMapLinear = GL_NEAREST_MIPMAP_LINEAR,
		NearestMipMapNearest = GL_NEAREST_MIPMAP_NEAREST
	};

	class Texture
	{
	  private:
		std::string name;
		std::string filename;
		int width{};
		int height{};
		unsigned int glID{};

		bool read(const std::string& path, TextureFilterMode minFilter, TextureFilterMode magFilter,
		          const NoteSkinTexture* skin = nullptr);
		bool readSprites(const std::string& path, size_t required);

	  public:
		std::vector<Sprite> sprites;

		Texture(const std::string& filename, TextureFilterMode min, TextureFilterMode mag);
		Texture(const std::string& filename, TextureFilterMode filter);
		Texture(const std::string& filename);
		explicit Texture(const NoteSkinTexture& skin);
		~Texture();
		Texture(const Texture&) = delete;
		Texture& operator=(const Texture&) = delete;
		Texture(Texture&& other) noexcept;
		Texture& operator=(Texture&& other) noexcept;

		inline int getWidth() const { return width; }
		inline int getHeight() const { return height; }
		inline unsigned int getID() const { return glID; }
		inline const std::string& getName() const { return name; }
		inline const std::string& getFilename() const { return filename; }

		void bind() const;
	};
}
