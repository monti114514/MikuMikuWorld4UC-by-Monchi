#include "BinaryReader.h"
#include "IO.h"
#include <cmath>
#include <stdexcept>

namespace IO
{
	BinaryReader::BinaryReader(const std::string& filename)
	{
		stream = NULL;
		std::wstring wFilename = mbToWideStr(filename);
		stream = _wfopen(wFilename.c_str(), L"rb");
		if (!stream)
			return;
		const auto length = _fseeki64(stream, 0, SEEK_END) == 0 ? _ftelli64(stream) : -1;
		if (length < 0 || _fseeki64(stream, 0, SEEK_SET) != 0)
		{
			close();
			throw std::runtime_error("Cannot determine score file size.");
		}
		size = end = static_cast<size_t>(length);
	}

	BinaryReader::~BinaryReader() { close(); }

	bool BinaryReader::isStreamValid() { return stream; }

	void BinaryReader::close()
	{
		if (stream)
			fclose(stream);

		stream = NULL;
	}

	void BinaryReader::beginSection(size_t offset, size_t limit)
	{
		if (!stream || offset < position || offset >= limit || limit > size ||
		    _fseeki64(stream, offset, SEEK_SET) != 0)
			throw std::runtime_error("Invalid score section offset.");
		position = offset;
		end = limit;
	}

	template<typename T> T BinaryReader::read()
	{
		T data{};
		if (!stream || sizeof(T) > end - position || fread(&data, sizeof(T), 1, stream) != 1)
			throw std::runtime_error("Incomplete score data.");
		position += sizeof(T);
		return data;
	}

	int BinaryReader::readCount(size_t minimumBytes)
	{
		const int count = readInt32();
		if (count < 0 || !minimumBytes || static_cast<size_t>(count) > (end - position) / minimumBytes)
			throw std::runtime_error("Invalid score entry count.");
		return count;
	}

	uint16_t BinaryReader::readUInt16() { return read<uint16_t>(); }
	uint32_t BinaryReader::readUInt32() { return read<uint32_t>(); }
	int16_t BinaryReader::readInt16() { return read<int16_t>(); }
	int32_t BinaryReader::readInt32() { return read<int32_t>(); }

	float BinaryReader::readSingle()
	{
		const float value = read<float>();
		if (!std::isfinite(value))
			throw std::runtime_error("Invalid numeric score value.");
		return value;
	}

	std::string BinaryReader::readString()
	{
		std::string data;
		while (const char c = read<char>())
			data += c;
		return data;
	}
}
