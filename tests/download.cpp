#include "gtest/gtest.h"
#include "logger.h"
#include "src/download.h"
#include "src/config.h"
#include "av_log.h"

class DownloadTest : public ::testing::Test {
protected:
	void SetUp() override {
		if (!Logger::instance().open()) {
			std::cout << "can not open log" << std::endl;
		}
	}

	void TearDown() override {
	}
};

TEST_F(DownloadTest, file) {
	auto& config = Config::instance();
	config.download.numberOfDownloadPerTime = 1;
	config.download.enable = true;

	//
	Download d;
	d.task(TaskProcessType::kFile, TEXT("/root/media"), TEXT("/root/downloads"));
}

TEST_F(DownloadTest, dir) {
	auto& config = Config::instance();
	config.download.numberOfDownloadPerTime = 1;
	config.download.enable = true;

	//
	Download d;
	d.task(TaskProcessType::kDir, TEXT("/root/media"), TEXT("/root/downloads"));
}

TEST_F(DownloadTest, space) {
	std::error_code ec;
	fs::space_info si = fs::space("/root/downloads", ec);
	if (ec) {
		std::cerr << "get disk space failed: " << ec.message() << std::endl;
	}
	constexpr auto G = 1024 * 1024 * 1024;
	logi("path: {}, total size: {} GB, free size: {} GB, available size (non-privileged): {} GB",
		av::str::toA("/root/downloads"), si.capacity / G, si.free / G, si.available / G);
}

TEST_F(DownloadTest, predouban) {
	MediaInfo media_info;
	const std::string file_path = "/root/media/穿越欧洲自然奇境/media_info.json";
	std::ifstream file(file_path, std::ios::in | std::ios::binary);
	if (!file.is_open()) logw("open file {} failed!", av::str::toA(file_path));
	//
	nlohmann::json j;
	try {
		j = nlohmann::json::parse(file);
		logi("parse json content {}", j.dump());
		j.get_to(media_info);
	}
	catch (const nlohmann::json::parse_error& e) {
		logw("json::parse_error {}", e.what());
		return;
	}
	catch (const std::exception& e) {
		logw("std::exception {}", e.what());
		return;
	}
	logi("media_info: width {}, height {}, video_format {}, scan_type {}, audio_format {}, title {}, channel {}, year {}, category {}, created_time {}, douban_id {}",
		media_info.width, media_info.height, av::str::toA(media_info.video_format), av::str::toA(media_info.scan_type),
		av::str::toA(media_info.audio_format), av::str::toA(media_info.title), av::str::toA(media_info.channel),
		av::str::toA(media_info.year), media_info.category, av::str::toA(media_info.created_time), media_info.douban_id);
}
