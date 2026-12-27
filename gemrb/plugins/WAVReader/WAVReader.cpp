// SPDX-FileCopyrightText: 2003 Contributors to the GemRB project <https://gemrb.org>
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "WAVReader.h"

#include <vector>

using namespace GemRB;

// WAVEFORMATEX structure (from MS SDK)
struct cWAVEFORMATEX {
	unsigned short wFormatTag; /* format type */
	unsigned short nChannels; /* number of channels (i.e. mono, stereo...) */
	unsigned int nSamplesPerSec; /* sample rate */
	unsigned int nAvgBytesPerSec; /* for buffer estimation */
	unsigned short nBlockAlign; /* block size of data */
	unsigned short wBitsPerSample; /* number of bits per sample of mono data */
	unsigned short cbSize; /* the count in bytes of the size of */
	/* extra information (after cbSize) */
};

struct RIFF_CHUNK {
	unsigned int fourcc;
	unsigned int length;
};

const unsigned char RIFF_4cc[] = {
	'R', 'I', 'F', 'F'
};
const unsigned char WAVE_4cc[] = {
	'W', 'A', 'V', 'E'
};
const unsigned char fmt_4cc[] = {
	'f', 'm', 't', ' '
};
const unsigned char fact_4cc[] = {
	'f', 'a', 'c', 't'
};
const unsigned char data_4cc[] = {
	'd', 'a', 't', 'a'
};

bool RawPCMReader::Import(DataStream* str)
{
	samples = str->Size();
	str->Seek(0, GEM_STREAM_START);
	if (is16bit) {
		samples >>= 1; // each sample has 16 bit
	}
	samplesLeft = samples;
	return true;
}

size_t RawPCMReader::read_samples(short* buffer, size_t count)
{
	if (count > samplesLeft) {
		count = samplesLeft;
	}
	size_t res = 0;
	if (count) {
		strret_t bytes = str->Read(buffer, count * (is16bit ? 2 : 1));
		if (bytes <= 0) {
			samplesLeft = 0;
			return 0;
		}
		res = static_cast<size_t>(bytes);
	}
	if (!is16bit) {
		char* alt_buff = (char*) buffer;
		strret_t i = res;
		while (i--) {
			alt_buff[(i << 1) + 1] = (char) (alt_buff[i] - 0x80);
			alt_buff[i << 1] = 0;
		}
	}
	if (is16bit) {
		res >>= 1;
	}
	samplesLeft -= res;
	return res;
}

// always outputs 16 bit samples, just like read_samples
size_t RawPCMReader::ReadSamplesIntoChannels(char* channel1, char* channel2, size_t numSamples)
{
	std::vector<short> buffer(numSamples);
	size_t frames = read_samples(buffer.data(), numSamples) / 2;

	for (size_t i = 0; i < frames; ++i) {
		memcpy(channel1 + i * 2, &buffer[i * 2], 2);
		memcpy(channel2 + i * 2, &buffer[i * 2 + 1], 2);
	}

	return frames;
}

bool WavPCMReader::Import(DataStream* stream)
{
	if (!RawPCMReader::Import(stream))
		return false;

	char Signature[4];
	stream->Read(Signature, 4);
	stream->Seek(0, GEM_STREAM_START);
	if (strnicmp(Signature, "RIFF", 4) != 0)
		return false;

	cWAVEFORMATEX fmt;
	RIFF_CHUNK r_hdr, fmt_hdr, data_hdr;
	unsigned int wave;
	memset(&fmt, 0, sizeof(fmt));

	//str->Read( &r_hdr, sizeof( r_hdr ) );
	//don't swap this
	str->Read(&r_hdr.fourcc, 4);
	str->ReadDword(r_hdr.length);
	//don't swap this
	str->Read(&wave, 4);
	if (memcmp(&r_hdr.fourcc, RIFF_4cc, 4) != 0 ||
	    memcmp(&wave, WAVE_4cc, 4) != 0) {
		return false;
	}

	//str->Read( &fmt_hdr, sizeof( fmt_hdr ) );
	//don't swap this
	str->Read(&fmt_hdr.fourcc, 4);
	str->ReadDword(fmt_hdr.length);
	if (memcmp(&fmt_hdr.fourcc, fmt_4cc, 4) != 0 ||
	    fmt_hdr.length > sizeof(cWAVEFORMATEX)) {
		return false;
	}
	memset(&fmt, 0, sizeof(fmt));
	str->Read(&fmt, fmt_hdr.length);

	if (fmt.wFormatTag != 1) {
		return false;
	}
	is16bit = (fmt.wBitsPerSample == 16);

	//str->Read( &data_hdr, sizeof( data_hdr ) );
	//don't swap this
	str->Read(&data_hdr.fourcc, 4);
	str->ReadDword(data_hdr.length);

	if (memcmp(&data_hdr.fourcc, fact_4cc, 4) == 0) {
		str->Seek(data_hdr.length, GEM_CURRENT_POS);
		//str->Read( &data_hdr, sizeof( data_hdr ) );
		// FourCC values are byte strings, not integers.
		str->Read(&data_hdr.fourcc, 4);
		str->ReadDword(data_hdr.length);
	}
	if (memcmp(&data_hdr.fourcc, data_4cc, 4) != 0) {
		return false;
	}

	// some files are truncated
	samples = std::min<size_t>(data_hdr.length, str->Remains());
	if (is16bit) {
		samples >>= 1;
	}
	samplesLeft = samples;
	channels = fmt.nChannels;
	sampleRate = fmt.nSamplesPerSec;
	return true;
}

#include "plugindef.h"

GEMRB_PLUGIN(0x11BB1288, "WAV File Importer")
PLUGIN_IE_RESOURCE(WavPCMReader, "wav", (ieWord) IE_WAV_CLASS_ID)
END_PLUGIN()
