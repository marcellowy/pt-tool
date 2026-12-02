#include "db.h"
#include "av_path.h"
#include "av_log.h"

bool DB::init(const std::tstring& db_path, const int32_t& pool_size) {
	auto dir = av::path::append(db_path, TEXT(".."));
	if (!av::path::exists(dir)) {
		if (!av::path::create_dir(dir)) {
			loge("Failed to create directory: {}", av::str::toUtf8(dir));
			return false;
		}
	}

	// Implementation of the init function
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		for (int32_t i = 0; i < pool_size; ++i) {
#ifdef UNICODE
			auto conn = std::make_shared<SQLite::Database>(av::str::toUtf8(db_path), SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
#else
			auto conn = std::make_shared<SQLite::Database>(db_path, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
#endif // UNICODE
			conn->setBusyTimeout(5000); // 等待锁释放，单位毫秒
			conn->exec("PRAGMA journal_mode=WAL;");
			available_db.push_back(std::move(conn));
		}
	}

	//
	if (!PreProcessDouban::instance().init()) {
		logw("Failed to initialize DML.");
		return false;
	}
	return true;
}

std::shared_ptr<SQLite::Database> DB::getConnection() {
	std::lock_guard<std::mutex> lock(m_mutex);
	if (available_db.empty()) {
		return nullptr;
	}
	auto conn = available_db.back();
	available_db.pop_back();
	return conn;
}

void DB::returnConnection(std::shared_ptr<SQLite::Database> conn) {
	std::lock_guard<std::mutex> lock(m_mutex);
	available_db.push_back(conn);
}

void DB::releaseAllConnections() {
	std::lock_guard<std::mutex> lock(m_mutex);
	available_db.clear();
}

bool PreProcessDouban::init() {
	DBConn conn;
	if (!conn.get()) {
		logw("Failed to get a database connection.");
		return false;
	}

	//
	try {
		conn.get()->exec(DML);
	}
	catch (const std::exception& e) {
		loge("Failed to execute DML: {}", e.what());
		return false;
	}
	return true;
}

void PreProcessDouban::insert(const std::string& douban_id) {
	DBConn conn;
	if (!conn.get()) {
		logw("Failed to get a database connection.");
		return;
	}

	try {
		SQLite::Statement query(*conn.get(), "INSERT INTO t_pre_douban_info (f_douban_id) VALUES (?)");
		query.bind(1, douban_id);
		query.exec();
	}
	catch (const std::exception& e) {
		loge("Failed to insert douban_id: {}", e.what());
	}
}

bool PreProcessDouban::exists(const std::string& douban_id) {
	DBConn conn;
	if (!conn.get()) {
		logw("Failed to get a database connection.");
		return false;
	}

	try {
		SQLite::Statement query(*conn.get(), "SELECT 1 FROM t_pre_douban_info WHERE f_douban_id = ?");
		query.bind(1, douban_id);
		return query.executeStep();
	}
	catch (const std::exception& e) {
		loge("Failed to check existence of douban_id: {}", e.what());
		return false;
	}
}

void PreProcessDouban::del(const std::string& douban_id) {
	DBConn conn;
	if (!conn.get()) {
		logw("Failed to get a database connection.");
		return;
	}

	try {
		SQLite::Statement query(*conn.get(), "DELETE FROM t_pre_douban_info WHERE f_douban_id = ?");
		query.bind(1, douban_id);
		query.exec();
	}
	catch (const std::exception& e) {
		loge("Failed to delete douban_id: {}", e.what());
	}
}
