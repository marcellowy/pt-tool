#include "video_codec.h"

namespace mteam {
	namespace video {
		static std::unordered_map<av::media::SourceVideoCodec, std::tstring> sourceVideoCodecMapString = {
			{av::media::SourceVideoCodec::Unknown, TEXT("Other")},
			{av::media::SourceVideoCodec::_h264, TEXT("H.264")},
			{av::media::SourceVideoCodec::_h265, TEXT("H.265")},
			{av::media::SourceVideoCodec::_vc1, TEXT("VC-1")},
			{av::media::SourceVideoCodec::_mpeg2, TEXT("MPEG-2")},
			{av::media::SourceVideoCodec::_xvid, TEXT("Xvid")},
			{av::media::SourceVideoCodec::_av1, TEXT("AV1")},
			{av::media::SourceVideoCodec::_vp8, TEXT("VP8/9")},
			{av::media::SourceVideoCodec::_vp9, TEXT("VP8/9")},
			{av::media::SourceVideoCodec::_avs, TEXT("AVS")},
			{av::media::SourceVideoCodec::_avs2, TEXT("AVS2")},
			{av::media::SourceVideoCodec::_cavs, TEXT("AVS+")},
			{av::media::SourceVideoCodec::_avs3, TEXT("AVS3")},
			{av::media::SourceVideoCodec::_hevc, TEXT("HEVC")},
		};

		Codec::Codec(const av::media::SourceVideoCodec& codec) : m_codec(codec)
		{
		}

		Codec::~Codec()
		{
		}

		void Codec::setSourceVideoCodec(const av::media::SourceVideoCodec& codec) {
			m_codec = codec;
		}

		CodecId Codec::getid() {
			switch (m_codec) {
			case av::media::SourceVideoCodec::_h264:
				return CodecId::_h264;
				break;
			case av::media::SourceVideoCodec::_h265:
				return CodecId::_h265;
				break;
			case av::media::SourceVideoCodec::_vc1:
				return CodecId::_vc1;
				break;
			case av::media::SourceVideoCodec::_mpeg2:
				return CodecId::_mpeg2;
				break;
			case av::media::SourceVideoCodec::_xvid:
				return CodecId::_xvid;
				break;
			case av::media::SourceVideoCodec::_av1:
				return CodecId::_av1;
				break;
			case av::media::SourceVideoCodec::_vp8:
				return CodecId::_vp8;
				break;
			case av::media::SourceVideoCodec::_vp9:
				return CodecId::_vp9;
				break;
			case av::media::SourceVideoCodec::_avs:
				return CodecId::_avs;
				break;
			case av::media::SourceVideoCodec::_avs2:
				return CodecId::_avs2;
				break;
			case av::media::SourceVideoCodec::_cavs:
				return CodecId::_cavs;
				break;
			case av::media::SourceVideoCodec::_avs3:
				return CodecId::_avs3;
				break;
			case av::media::SourceVideoCodec::_hevc:
				return CodecId::_hevc;
				break;
			case av::media::SourceVideoCodec::Unknown:
				return CodecId::Unknown;
				break;
			default:
				break;
			}
			return CodecId::Unknown;
		}

		std::tstring Codec::getText() {
			if (sourceVideoCodecMapString.contains(m_codec))
			{
				return sourceVideoCodecMapString[m_codec];
			}
			return sourceVideoCodecMapString[av::media::SourceVideoCodec::Unknown];
		}
	}
}
