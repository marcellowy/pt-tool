// test.cpp: 定义应用程序的入口点。
//

#include <csignal>
#include <atomic>

#include "main.h"
#include <curl/curl.h>
#include "httplib.h"

#include "av_async.h"
#include "av_env.h"
#include "av_log.h"
#include "av_worker.h"

#include "config.h"
#include "logger.h"
#include "error_code.h"

#include "publish.h"
#include "download.h"
#include "db.h"
#include "mteam/mteam.h"

#include "server.h"

using namespace std;

int main()
{
#ifdef _WIN32
	SetConsoleOutputCP(CP_UTF8);
	SetConsoleCP(CP_UTF8);
#endif

	curl_global_init(CURL_GLOBAL_DEFAULT);
	av::async::Exit exit([] {

		// 停止curl
		curl_global_cleanup();

		// 停止全局工作线程
		av::worker::shutdown_global_worker();
		});

	if (!Logger::instance().open()) {
		return static_cast<int>(ErrorCode::ErrOpenLogFailed);
	}

	std::tstring config_file = TEXT("config.toml");
	if (!Config::instance().parse(config_file)) {
		loge("parse config.toml failed");
		return static_cast<int>(ErrorCode::ErrParseConfigFileFailed);
	}
	auto& config = Config::instance();
	logi("server start ================================== debug = {}, debug_type = {}", config.debug, config.debug_type);

	//
	if (!DB::instance().init(av::path::append(av::path::get_exe_dir(), TEXT("data.db")), 10)) {
		loge("Failed to initialize database.");
		return static_cast<int>(ErrorCode::ErrInitDatabaseFailed);
	}
	av::async::Exit db_exit([] {
		DB::instance().releaseAllConnections();
	});

	//
	std::shared_ptr<Site> ptr = std::make_shared<mteam::Mteam>(
		config.mteam.api_url, config.mteam.api_key,
		config.mteam.img_api_url, config.mteam.img_api_key,
		config.tgbot.token, config.tgbot.chat_id, config.debug
	);
	Publish publish(ptr, config.mteam.seed_dir, config.tgbot.token, config.tgbot.chat_id);

	// debug publish
	if (config.debug && (config.debug_type == 1 || config.debug_type == 2)) {
		publish.task();
		return static_cast<int>(ErrorCode::Success);
	}

	//
	Download download(ptr);

	// debug download
	if (config.debug && config.debug_type == 3) {
		download.task(TaskProcessType::kAll, config.download.source_dir, config.mteam.seed_dir);
		return static_cast<int>(ErrorCode::Success);
	}

	//
		//
	if (!config.debug) {
		if (!publish.start()) {
			logw("start publish cron failed");
			return static_cast<int>(ErrorCode::ErrStartCronFailed);
		}

		//
		if (!download.start()) {
			logw("start download cron failed");
			return static_cast<int>(ErrorCode::ErrStartCronFailed);
		}
	}


	//
	Server server;
	if (config.server.enable) {
		server.Start(av::str::toA(config.server.host), config.server.port);
	}
	else {
		logi("server is disabled");
	}

	return static_cast<int>(ErrorCode::Success);
}
