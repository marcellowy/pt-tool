
#ifndef TEST_DB_H_
#define TEST_DB_H_

#include "av_string.h"
#include <mutex>
#include "av_singleton.h"
#include <SQLiteCpp/SQLiteCpp.h>

class DB : public av::Singleton<DB> {
	friend class av::Singleton<DB>;
public:
	// Initialize the database connection
	bool init(const std::tstring& db_path, const int32_t& pool_size);

	// Get a connection from the pool
	std::shared_ptr<SQLite::Database> getConnection();

	// Return a connection to the pool
	void returnConnection(std::shared_ptr<SQLite::Database> conn);

	// Release all connections in the pool
	void releaseAllConnections();
private:
	std::vector<std::shared_ptr<SQLite::Database>> available_db;
	std::mutex m_mutex;
};

class DBConn {
public:
	DBConn() {
		conn = DB::instance().getConnection();
	}
	~DBConn() {
		DB::instance().returnConnection(conn);
	}
	std::shared_ptr<SQLite::Database> get() {
		return conn;
	}
private:
	std::shared_ptr<SQLite::Database> conn;
};

// PreProcessDouban class definition
class PreProcessDouban : public av::Singleton<PreProcessDouban> {
	friend class av::Singleton<PreProcessDouban>;
public:
	bool init();
	void insert(const std::string& douban_id);
	bool exists(const std::string& douban_id);
	void del(const std::string& douban_id);
private:
	const std::string DML = R"(CREATE TABLE IF NOT EXISTS t_pre_douban_info(
		f_douban_id TEXT NOT NULL UNIQUE DEFAULT ''
	))";
};

#endif // !TEST_DB_H_
