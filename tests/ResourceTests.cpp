#include "NoteSkin.h"
#include "Rendering/Texture.h"
#include "Rendering/Framebuffer.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_WINDOWS_UTF8
#include "stb_image.h"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>

namespace fs = std::filesystem;
using namespace MikuMikuWorld;

namespace
{
	// Exercise texture decoding, moves and destruction without a display or GPU.
	std::set<GLuint> textures, framebuffers, renderbuffers;
	GLuint nextId = 1;

	void stubGL()
	{
		glGenTextures = [](GLsizei, GLuint* id) { textures.insert(*id = nextId++); };
		glGenFramebuffers = [](GLsizei, GLuint* id) { framebuffers.insert(*id = nextId++); };
		glGenRenderbuffers = [](GLsizei, GLuint* id) { renderbuffers.insert(*id = nextId++); };
		glDeleteTextures = [](GLsizei, const GLuint* id) { assert(textures.erase(*id) == 1); };
		glDeleteFramebuffers = [](GLsizei, const GLuint* id) { assert(framebuffers.erase(*id) == 1); };
		glDeleteRenderbuffers = [](GLsizei, const GLuint* id) { assert(renderbuffers.erase(*id) == 1); };
		glBindTexture = glBindFramebuffer = glBindRenderbuffer = [](GLenum, GLuint) {};
		glTexImage2D = [](GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) {};
		glGenerateMipmap = [](GLenum) {};
		glTexParameteri = [](GLenum, GLenum, GLint) {};
		glRenderbufferStorage = [](GLenum, GLenum, GLsizei, GLsizei) {};
		glFramebufferTexture2D = [](GLenum, GLenum, GLenum, GLuint, GLint) {};
		glFramebufferRenderbuffer = [](GLenum, GLenum, GLenum, GLuint) {};
		glCheckFramebufferStatus = [](GLenum) -> GLenum { return GL_FRAMEBUFFER_COMPLETE; };
	}
}

int main(int argc, char** argv)
{
	stubGL();
	const auto root = fs::temp_directory_path() / ("MMW-skins-" + std::to_string(
	    std::chrono::steady_clock::now().time_since_epoch().count()));
	assert(fs::create_directory(root));
	fs::copy("../../MikuMikuWorld/res/textures/defaults", root / "defaults", fs::copy_options::recursive);
	fs::create_directory(root / "spr");

	// Optional v2.0.x release directory for migration checks, never written to.
	if (argc == 2)
	{
		for (const auto& file : fs::recursive_directory_iterator(root / "defaults"))
		{
			if (!file.is_regular_file())
				continue;
			auto rel = file.path().lexically_relative(root / "defaults");
			fs::copy_file(fs::path(argv[1]) / rel, root / rel);
		}
	}

	const auto dir = root.u8string() + "/";
	{
		Framebuffer buffer(10, 10);
		buffer.resize(40, 40);
		std::vector<Texture> loaded;
		for (const auto& asset : resolveNoteSkin(dir))
		{
			assert(asset.image == asset.defaultImage && asset.layout == asset.defaultLayout);
			loaded.emplace_back(asset);
			assert(loaded.back().sprites.size() >= asset.requiredSprites);
		}
		assert(loaded.size() == 7);
		loaded.erase(loaded.begin());
		assert(textures.size() == loaded.size() + 1);
	}
	assert(textures.empty() && framebuffers.empty() && renderbuffers.empty());

	auto note = [&]() {
		auto assets = resolveNoteSkin(dir);
		auto it = std::find_if(assets.begin(), assets.end(), [](const NoteSkinTexture& asset) {
			return fs::path(asset.defaultImage).filename() == "notes2.png";
		});
		assert(it != assets.end());
		return *it;
	};
	const auto png = root / "notes2.png";
	const auto spr = root / "spr/notes2.txt";
	fs::copy_file(root / "defaults/notes1.png", png, fs::copy_options::overwrite_existing);
	assert(fs::u8path(Texture(note()).getFilename()) == png);
	std::ofstream(spr) << "2,3,40,50\n";
	assert(Texture(note()).sprites.front().getWidth() == 40);
	std::ofstream(spr) << "1,2\n";
	assert(fs::u8path(Texture(note()).getFilename()) == png);
	assert(Texture(note()).sprites.front().getWidth() != 40);
	std::ofstream(png) << "not a png";
	assert(Texture(note()).getFilename() == note().defaultImage);
	assert(fs::file_size(png) == 9);
	assert(textures.empty());
	fs::remove_all(root);
}
