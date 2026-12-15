#pragma once
#include <stdio.h>
#include <string>

namespace IO
{
	class BinaryReader
	{
	  private:
		FILE* stream;
		size_t size{}, position{}, end{};
		template<typename T> T read();

	  public:
		BinaryReader(const std::string& filename);
		~BinaryReader();
		BinaryReader(const BinaryReader&) = delete;
		BinaryReader& operator=(const BinaryReader&) = delete;

		bool isStreamValid();
		void close();

		size_t getFileSize() const { return size; }
		size_t getStreamPosition() const { return position; }
		void beginSection(size_t offset, size_t limit);
		int readCount(size_t minimumBytes);

		int16_t readInt16();
		int32_t readInt32();
		uint16_t readUInt16();
		uint32_t readUInt32();
		float readSingle();
		std::string readString();
	};
}
