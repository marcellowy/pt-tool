#include "config.h"
#include <iostream>

bool Config::parse(const std::tstring& toml_file) {
	std::tstring tv_name_file = TEXT("");
	try {

		// config.toml
		const auto config = toml::parse_file(av::str::toA(toml_file));
		log.dir = av::str::toT(config["log"]["dir"].value_or(log.dir));
		log.max_file_size = config["log"]["max_size"].value_or(log.max_file_size);
		log.max_file_count = config["log"]["max_count"].value_or(log.max_file_count);
		auto log_level = config["log"]["level"].value_or("info");
		log.level = spdlog::level::from_str(log_level);

		//
		debug = config["debug"].value_or(false);
		debug_type = config["debug_type"].value_or(-1);

		// server
		server.enable = config["server"]["enable"].value_or(false);
		server.host = av::str::toT(config["server"]["host"].value_or(""));
		server.port = config["server"]["port"].value_or(0);

		// translate api
		auto val = config["rapidapi"]["channel"].value_or(0);
		if (val == 1) {
			rapidapi.channel = av::translate::TranslateType::kFreeGoogleTranslate;
		}
		else if (val == 2) {
			rapidapi.channel = av::translate::TranslateType::kTranslate;
		}
		else if (val == 3) {
			rapidapi.channel = av::translate::TranslateType::kGoogleCloudTranslate;
		}
		rapidapi.key = av::str::toT(config["rapidapi"]["key"].value_or(""));
		rapidapi.host = av::str::toT(config["rapidapi"]["host"].value_or(""));

		// tv map file
		tv_name_file = av::str::toT(config["tvname"]["file"].value_or(""));
		if (tv_name_file.empty()) {
			loge("tv_name_file is empty");
			return false;
		}

		// tv name,  config_tv_name.toml
		const auto config_tv = toml::parse_file(av::str::toA(tv_name_file));
		if (!config_tv["TVNameMap"].is_array()) {
			loge("TVNameMap not array");
			return false;
		}
		if (auto arr = config_tv["TVNameMap"].as_array()) {
			for (const auto& item : *arr) {
				const auto& table = *item.as_table();
				TVName n;
				n.match = av::str::toT(table["match"].value_or(""));
				n.title_prefix = av::str::toT(table["titlePrefix"].value_or(""));
				n.sub_title_prefix = av::str::toT(table["subTitleText"].value_or(""));
				tv_name.emplace_back(n);
			}
		}

		// mteam
		mteam.seed_dir = av::str::toT(config["mteam"]["seed_dir"].value_or(""));
		mteam.source_id = config["mteam"]["source_id"].value_or(0);
		mteam.group_id = config["mteam"]["group_id"].value_or(0);
		mteam.api_key = av::str::toT(config["mteam"]["api_key"].value_or(""));
		mteam.api_url = av::str::toT(config["mteam"]["api_url"].value_or(""));
		mteam.img_api_key = av::str::toT(config["mteam"]["img_api_key"].value_or(""));
		mteam.img_api_url = av::str::toT(config["mteam"]["img_api_url"].value_or(""));

		// tgbot
		tgbot.token = av::str::toT(config["tgbot"]["token"].value_or(""));
		tgbot.chat_id = av::str::toT(config["tgbot"]["chat_id"].value_or(""));

		// PTGen
		ptgen.url = av::str::toT(config["ptgen"]["url"].value_or(""));

		// download
		download.enable = config["download"]["enable"].value_or(false);
		download.numberOfDownloadPerTime = config["download"]["number_of_downloads_per_time"].value_or(1);
		download.source_dir = av::str::toT(config["download"]["source_dir"].value_or(""));

		// delete_in_dir
		{
			std::vector<std::string> tmp;
			if (config["download"].as_table()->contains("delete_in_dir")) {
				if (const toml::array* arr = config["download"]["delete_in_dir"].as_array()) {
					tmp.reserve(arr->size()); // 可选：预分配内存
					for (const auto& node : *arr) {
						// 2. 逐个元素转换，如果不是字符串则使用默认值 ""（或者你可以用 try/catch）
						tmp.push_back(node.value_or<std::string>(""));
					}
				}
			}
			for (const auto& item : tmp) {
				if (item != "")download.delete_in_dir.push_back(av::str::toT(item));
			}
		}

		// publish cycle
		if (auto* patterns = config.at_path("mteam.publish_cycle.pattern").as_array()) {
			for (auto&& node : *patterns) {
				if (auto* tbl = node.as_table()) {
					PublishCycle cycle;
					std::string_view name = (*tbl)["name"].as_string()->get();
					std::string_view cron = (*tbl)["pattern"].as_string()->get();
					cycle.name = av::str::toT(std::string(name));
					cycle.pattern = av::str::toT(std::string(cron));
					mteam.publish_cycle.push_back(cycle);

				}
			}
		}

		// download cycle
		if (auto* patterns = config.at_path("mteam.download_cycle.pattern").as_array()) {
			for (auto&& node : *patterns) {
				if (auto* tbl = node.as_table()) {
					PublishCycle cycle;
					std::string_view name = (*tbl)["name"].as_string()->get();
					std::string_view cron = (*tbl)["pattern"].as_string()->get();
					cycle.name = av::str::toT(std::string(name));
					cycle.pattern = av::str::toT(std::string(cron));
					mteam.download_cycle.push_back(cycle);
				}
			}
		}
	}
	catch (const toml::parse_error& e) {
		loge("parse {} {} failed, err {}",
			av::str::toA(toml_file), av::str::toA(tv_name_file), e.what());
		return false;
	}

	return true;
}
