#pragma once
#include <stdio.h>
#include <string>

namespace IO
{
	class BinaryWriter
	{
	  private:
		FILE* stream;
		void write(const void* data, size_t length);

	  public:
		BinaryWriter(const std::string& filename);
		~BinaryWriter();
		BinaryWriter(const BinaryWriter&) = delete;
		BinaryWriter& operator=(const BinaryWriter&) = delete;

		bool isStreamValid();
		void close();
		void flush();

		uint32_t getStreamPosition();

		void seek(size_t pos);
		void writeInt16(uint16_t data);
		void writeInt32(uint32_t data);
		void writeSingle(float data);
		void writeString(const std::string& data);
		void writeNull(size_t length);
	};
}
