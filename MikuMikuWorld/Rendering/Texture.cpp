#include "../File.h"
#include "../NoteSkin.h"
#include "Texture.h"
#include <glad/glad.h>
#include "stb_image.h"
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <utility>

using namespace IO;

namespace MikuMikuWorld
{
	Texture::Texture(const std::string& filename)
	    : Texture(filename, TextureFilterMode::Linear, TextureFilterMode::Linear)
	{
	}

	Texture::Texture(const std::string& filename, TextureFilterMode min, TextureFilterMode mag)
	{
		read(filename, min, mag);
	}

	Texture::Texture(const NoteSkinTexture& skin)
	{
		constexpr auto filter = TextureFilterMode::Linear;
		if (read(skin.image, filter, filter, &skin))
			return;

		if (skin.image != skin.defaultImage && read(skin.defaultImage, filter, filter, &skin))
			return;

		throw std::runtime_error("Missing or invalid note skin image or sprite layout: " + skin.defaultImage);
	}

	Texture::Texture(const std::string& filename, TextureFilterMode filter)
	    : Texture(filename, filter, filter)
	{
	}

	void Texture::bind() const { glBindTexture(GL_TEXTURE_2D, glID); }

	Texture::~Texture()
	{
		if (glID)
			glDeleteTextures(1, &glID);
	}

	Texture::Texture(Texture&& other) noexcept { *this = std::move(other); }

	Texture& Texture::operator=(Texture&& other) noexcept
	{
		if (this != &other)
		{
			std::swap(glID, other.glID);
			width = other.width;
			height = other.height;
			name = std::move(other.name);
			filename = std::move(other.filename);
			sprites = std::move(other.sprites);
		}
		return *this;
	}

	bool Texture::readSprites(const std::string& path, size_t required)
	{
		std::ifstream input(std::filesystem::u8path(path));
		std::vector<Sprite> parsed;
		std::string line;
		while (std::getline(input, line))
		{
			std::istringstream row(line);
			row >> std::ws;
			if (row.eof() || row.peek() == '#')
				continue;

			int x, y, w, h;
			char a, b, c;
			if (!(row >> x >> a >> y >> b >> w >> c >> h) || a != ',' || b != ',' || c != ',' ||
			    x < 0 || y < 0 || w <= 0 || h <= 0 || x > width - w || y > height - h)
				return false;
			parsed.emplace_back(name, x, y, w, h);
		}
		if (input.bad() || parsed.size() < required)
			return false;

		sprites = std::move(parsed);
		return true;
	}

	bool Texture::read(const std::string& path, TextureFilterMode minFilter, TextureFilterMode magFilter,
	                   const NoteSkinTexture* skin)
	{
		filename = path;
		name = File::getFilenameWithoutExtension(path);
		stbi_set_flip_vertically_on_load(0);
		std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> data(
		    stbi_load(path.c_str(), &width, &height, nullptr, 4), &stbi_image_free);

		if (skin)
		{
			if (!data)
				return false;
			const auto& layout = path == skin->image ? skin->layout : skin->defaultLayout;
			if (!readSprites(layout, skin->requiredSprites) &&
			    (layout == skin->defaultLayout || !readSprites(skin->defaultLayout, skin->requiredSprites)))
				return false;
		}
		else
		{
			if (!data)
				width = height = 1;
			const auto layout = File::getFilepath(path) + "spr/" + name + ".txt";
			if (!File::exists(layout) || !readSprites(layout, 1))
				sprites.emplace_back(name, 0, 0, width, height);
		}

		glGenTextures(1, &glID);
		glBindTexture(GL_TEXTURE_2D, glID);
		const unsigned char blank[4]{};
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
		             data ? data.get() : blank);
		glGenerateMipmap(GL_TEXTURE_2D);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (GLint)minFilter);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (GLint)magFilter);

		glBindTexture(GL_TEXTURE_2D, 0);
		return true;
	}
}
