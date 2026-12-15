#include "BinaryWriter.h"
#include "IO.h"
#include <stdexcept>

namespace IO
{
	BinaryWriter::BinaryWriter(const std::string& filename)
	{
		stream = NULL;
		std::wstring wFilename = mbToWideStr(filename);
		stream = _wfopen(wFilename.c_str(), L"wb");
	}
	BinaryWriter::~BinaryWriter()
	{
		if (stream)
			fclose(stream);
	}

	bool BinaryWriter::isStreamValid() { return stream != nullptr; }

	void BinaryWriter::close()
	{
		if (!stream)
			return;
		flush();
		auto* file = stream;
		stream = nullptr;
		if (fclose(file) != 0)
			throw std::runtime_error("Failed to close score file.");
	}

	void BinaryWriter::flush()
	{
		if (!stream || fflush(stream) != 0 || ferror(stream))
			throw std::runtime_error("Failed to write score data.");
	}

	uint32_t BinaryWriter::getStreamPosition()
	{
		auto pos = stream ? _ftelli64(stream) : -1;
		if (pos < 0 || pos > UINT32_MAX)
			throw std::runtime_error("Invalid score file position.");
		return static_cast<uint32_t>(pos);
	}

	void BinaryWriter::seek(size_t pos)
	{
		if (!stream || _fseeki64(stream, pos, SEEK_SET) != 0)
			throw std::runtime_error("Failed to seek in score file.");
	}

	void BinaryWriter::write(const void* data, size_t length)
	{
		if (!stream || fwrite(data, 1, length, stream) != length)
			throw std::runtime_error("Failed to write score data.");
	}

	void BinaryWriter::writeInt16(uint16_t data) { write(&data, sizeof(data)); }
	void BinaryWriter::writeInt32(uint32_t data) { write(&data, sizeof(data)); }
	void BinaryWriter::writeSingle(float data) { write(&data, sizeof(data)); }

	void BinaryWriter::writeNull(size_t length)
	{
		constexpr uint8_t zeros[32]{};
		while (length)
		{
			const size_t count = length < sizeof(zeros) ? length : sizeof(zeros);
			write(zeros, count);
			length -= count;
		}
	}

	void BinaryWriter::writeString(const std::string& data)
	{
		write(data.c_str(), data.size() + 1);
	}
}
