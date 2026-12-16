#include "SonolusSerializer.h"
#include "../../Constants.h"
#include "../../IO.h"
#include "../../File.h"
#include "../../Application.h"
#include "../../ApplicationConfiguration.h"
#include "../../Colors.h"
#include <algorithm>

#include "SonolusDebug.h"

using json = nlohmann::json;
using namespace Sonolus;

namespace MikuMikuWorld
{
	void SonolusSerializer::serialize(const Score& score, std::string filename)
	{
		LevelData levelData = engine->serialize(score);
		std::string serializedData = json(levelData).dump(prettyDump ? 2 : -1);
		std::vector<uint8_t> serializedBytes(serializedData.begin(), serializedData.end());
		if (compressData)
			serializedBytes = IO::deflateGzip(serializedBytes);

		if (serializedBytes.empty())
			throw std::runtime_error("Failed to encode LevelData.");
		IO::writeFile(std::filesystem::u8path(filename), [&](std::ostream& out) {
			out.write(reinterpret_cast<const char*>(serializedBytes.data()), serializedBytes.size());
		}, true);
	}

	Score SonolusSerializer::deserialize(std::string filename)
	{
		IO::File levelFile(filename, IO::FileMode::ReadBinary);
		levelFile.requireOpen();
		std::vector<uint8_t> bytes = levelFile.readAllBytes();
		levelFile.close();
		if (IO::isGzipCompressed(bytes))
			bytes = IO::inflateGzip(bytes);
		json levelDataJson = json::parse(std::string(bytes.begin(), bytes.end()));
		LevelData levelData;
		levelDataJson.get_to(levelData);

		return engine->deserialize(levelData);
	}

	double SonolusEngine::toBgmOffset(float musicOffset)
	{
		return musicOffset == 0 ? 0.0 : roundOff(-musicOffset / 1000.0);
	}

	LevelDataEntity SonolusEngine::toBpmChangeEntity(const Tempo& tempo)
	{
		return { "#BPM_CHANGE", { { "#BEAT", ticksToBeats(tempo.tick) }, { "#BPM", tempo.bpm } } };
	}

	SonolusEngine::RealType SonolusEngine::ticksToBeats(TickType ticks, TickType beatTicks)
	{
		return roundOff(static_cast<RealType>(ticks) / beatTicks);
	}

	SonolusEngine::RealType SonolusEngine::widthToSize(WidthType width)
	{
		return static_cast<RealType>(width) / 2;
	}

	SonolusEngine::RealType SonolusEngine::toSonolusLane(LaneType lane, WidthType width)
	{
		return (lane - 6) + (static_cast<RealType>(width) / 2);
	}

	float SonolusEngine::fromBgmOffset(double bgmOffset)
	{
		return bgmOffset == 0 ? 0.f : -bgmOffset * 1000;
	}

	bool SonolusEngine::fromBpmChangeEntity(const Sonolus::LevelDataEntity& bpmChangeEntity,
	                                        Tempo& tempo)
	{
		float beat;
		if (!bpmChangeEntity.tryGetDataValue("#BEAT", beat))
		{
			PRINT_DEBUG("Missing #BEAT key on #BPM_CHANGE");
			return false;
		}
		tempo.tick = beatsToTicks(beat);
		if (!bpmChangeEntity.tryGetDataValue("#BPM", tempo.bpm))
		{
			PRINT_DEBUG("Missing #BPM key on #BPM_CHANGE");
			return false;
		}
		return true;
	}

	SonolusEngine::TickType SonolusEngine::beatsToTicks(RealType beats, TickType beatTicks)
	{
		return std::lround(beats * beatTicks);
	}

	SonolusEngine::WidthType SonolusEngine::sizeToWidth(RealType size) { return size * 2; }

	SonolusEngine::LaneType SonolusEngine::toNativeLane(RealType lane, RealType size)
	{
		return lane - size + 6;
	}
}
