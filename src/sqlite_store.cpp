#include "sqlite_store.h"
#include <stdexcept>
#include <string>
#include <utility>

namespace evse{

    SqliteStore::SqliteStore(std::string databasePath):databasePath_(std::move(databasePath)){
        if(databasePath_.empty()){
            throw std::invalid_argument("database path must not be empty");
        }
        const int openResult = ::sqlite3_open_v2(
            databasePath_.c_str(),
            &database_,
            SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
            nullptr
        );
        if(openResult != SQLITE_OK){
            const std::string errorMessage =database_ != nullptr ? :: sqlite3_errmsg(database_) : ::sqlite3_errstr(openResult);
            if(database_ != nullptr){
                ::sqlite3_close(database_);
                database_ =nullptr;
            }
            throw  std::runtime_error(std::string("open SQLite database failed: ") + errorMessage);
        }try{
            initializeSchema();
        }catch(...){
            ::sqlite3_close(database_);
            databasePath_ = nullptr;
            throw;
        }
    }

    SqliteStore::~SqliteStore(){
        if(database_ != nullptr){
            ::sqlite3_close(database_);
            database_ = nullptr;
        }
    }

    void SqliteStore::execute(const char *sql) const{
        if(sql == nullptr){
            throw std::invalid_argument("SQL must not be null");
        }

        char *sqliteError = nullptr;
        const int executeResult = ::sqlite3_exec(
            database_,
            sql,
            nullptr,
            nullptr,
            &sqliteError
        );

        if(executeResult != SQLITE_OK){
            const std::string errorMessage = 
            sqliteError != nullptr 
                ? sqliteError 
                : ::sqlite3_errmsg(database_); 
                if(sqliteError != nullptr){
                    ::sqlite3_free(sqliteError);
                }

                throw std::runtime_error( // 把SQL错误转换成C++异常
            std::string("execute SQLite statement failed: ") + errorMessage);
        }
    }

    void SqliteStore::initializeSchema() {
        constexpr const char *createTableSql =
        "CREATE TABLE IF NOT EXISTS charging_records (" // 创建充电记录表
        "session_id TEXT PRIMARY KEY," // 会话编号作为唯一主键
        "gun_id INTEGER NOT NULL," // 保存充电枪编号
        "energy_kwh REAL NOT NULL CHECK(energy_kwh >= 0)," // 保存非负充电量
        "cost_cents REAL NOT NULL CHECK(cost_cents >= 0)," // 保存非负费用
        "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP" // 自动保存创建时间
        ");"; 
        execute(createTableSql);
    }

    bool SqliteStore::saveChargingRecord(const ChargingRecord &record){
        if(record.sessionId.empty()){
            throw std::invalid_argument("session id must not be empty");
        }
         if (record.gunId <= 0) { // 充电枪编号必须为正数
        throw std::invalid_argument("gun id must be positive"); // 拒绝无效充电枪编号
        }

        if (!std::isfinite(record.energyKwh) || record.energyKwh < 0.0) { // 电量必须有限且非负
        throw std::invalid_argument("energy must be finite and non-negative"); // 拒绝无效电量
        }

        if (!std::isfinite(record.costCents) || record.costCents < 0.0) { // 费用必须有限且非负
        throw std::invalid_argument("cost must be finite and non-negative"); // 拒绝无效费用
        }

        constexpr const char *insertSql =
        "INSERT INTO charging_records (" // 指定插入目标表
        "session_id, gun_id, energy_kwh, cost_cents" // 指定需要写入的四列
        ") VALUES (?, ?, ?, ?) " // 使用四个占位符接收绑定参数
        "ON CONFLICT(session_id) DO NOTHING;";

        sqlite3_stmt *statement = nullptr;

        const int prepareResult = ::sqlite3_prepare_v2(
        database_, // 当前数据库连接
        insertSql, // 需要编译的SQL文本
        -1, // -1表示SQL文本以空字符结尾
        &statement, // 接收SQLite创建的语句对象
        nullptr 
        );
        if(prepareResult != SQLITE_OK){
            throw std::runtime_error( // 把SQLite错误转换成C++异常
            std::string("prepare insert charging record failed: ") + // 添加错误位置
            ::sqlite3_errmsg(database_) // 添加SQLite详细错误
        );
        }
        const int bindSessionResult = ::sqlite3_bind_text(
        statement, // 当前预编译SQL语句
        1, // 第一个问号占位符
        record.sessionId.c_str(), // sessionId的C字符串地址
        -1, // -1表示字符串以空字符结尾
        SQLITE_TRANSIENT
        );

        if(bindSessionResult != SQLITE_OK){
            const std::string errorMessage = ::sqlite3_errmsg(database_);
            ::sqlite3_finalize(statement);
            throw std::runtime_error( // 抛出绑定失败异常
            std::string("bind session id failed: ") + errorMessage // 组合错误信息
        );
        }

        const  int bindGunResult = ::sqlite3_bind_int( // 绑定第二个占位符gun_id
        statement, // 当前预编译SQL语句
        2, // 第二个问号占位符
        record.gunId // 充电枪编号
        );

        if (bindGunResult != SQLITE_OK) { // 检查gunId是否绑定成功
        const std::string errorMessage = ::sqlite3_errmsg(database_); // 保存SQLite错误信息
        ::sqlite3_finalize(statement); // 释放语句对象
        throw std::runtime_error( // 抛出绑定失败异常
            std::string("bind gun id failed: ") + errorMessage // 组合错误信息
        );
        }
        const int bindEnergyResult = ::sqlite3_bind_double( // 绑定第三个占位符energy_kwh
        statement, // 当前预编译SQL语句
        3, // 第三个问号占位符
        record.energyKwh // 本次充电电量
        );
         if (bindEnergyResult != SQLITE_OK) { // 检查电量是否绑定成功
        const std::string errorMessage = ::sqlite3_errmsg(database_); // 保存SQLite错误信息
        ::sqlite3_finalize(statement); // 释放语句对象
        throw std::runtime_error( // 抛出绑定失败异常
            std::string("bind energy failed: ") + errorMessage // 组合错误信息
        );
        }
         const int bindCostResult = ::sqlite3_bind_double( // 绑定第四个占位符cost_cents
        statement, // 当前预编译SQL语句
        4, // 第四个问号占位符
        record.costCents // 本次充电费用
    );

    if (bindCostResult != SQLITE_OK) { // 检查费用是否绑定成功
        const std::string errorMessage = ::sqlite3_errmsg(database_); // 保存SQLite错误信息
        ::sqlite3_finalize(statement); // 释放语句对象
        throw std::runtime_error( // 抛出绑定失败异常
            std::string("bind cost failed: ") + errorMessage // 组合错误信息
        );
    }

    const int stepResult = ::sqlite3_step(statement); // 真正执行参数化INSERT语句

    if (stepResult != SQLITE_DONE) { // INSERT正常完成时必须返回SQLITE_DONE
        const std::string errorMessage = ::sqlite3_errmsg(database_); // 在释放语句前保存错误
        ::sqlite3_finalize(statement); // 释放预编译语句
        throw std::runtime_error( // 抛出执行失败异常
            std::string("insert charging record failed: ") + errorMessage // 组合错误信息
        );
    }

    const bool inserted = ::sqlite3_changes(database_) > 0; // 判断本次是否真正插入了一行

    const int finalizeResult = ::sqlite3_finalize(statement); // 释放sqlite3_stmt语句对象

    if (finalizeResult != SQLITE_OK) { // 检查语句对象是否正常释放
        throw std::runtime_error( // 抛出清理阶段错误
            std::string("finalize insert statement failed: ") + // 添加错误位置
            ::sqlite3_errmsg(database_) // 添加SQLite详细错误
        );
    }

    return inserted; // 新插入返回true，重复sessionId返回false
}
std::optional<ChargingRecord> SqliteStore::findChargingRecord(const std::string &sessionId) const{
    if (sessionId.empty()) { // 查询条件不能为空
        throw std::invalid_argument("session id must not be empty"); // 拒绝无效查询参数
    }
    constexpr const char *selectSql =
    "SELECT session_id, gun_id, energy_kwh, cost_cents "
    "FROM charging_records " 
    "WHERE session_id = ?;";

    sqlite3_stmt *statement = nullptr;

    const int prepareResult = ::sqlite3_prepare_v2(
         database_,
         selectSql,
         -1,
         &statement,
         nullptr
    );

    if (prepareResult != SQLITE_OK) { // 检查查询语句是否编译成功
        throw std::runtime_error( // 把SQLite错误转换成C++异常
            std::string("prepare select charging record failed: ") + // 添加错误位置
            ::sqlite3_errmsg(database_) // 添加SQLite错误原因
        );
    }

    const int bindResult = ::sqlite3_bind_text(
        statement, // 当前查询语句
        1, // 第一个问号占位符
        sessionId.c_str(), // 会话编号字符串
        -1, // 字符串以空字符结尾
        SQLITE_TRANSIENT // 让SQLite复制字符串内容
    );

     if (bindResult != SQLITE_OK) { // 检查查询参数是否绑定成功
        const std::string errorMessage = ::sqlite3_errmsg(database_); // 保存错误信息
        ::sqlite3_finalize(statement); // 释放查询语句对象
        throw std::runtime_error( // 抛出参数绑定异常
            std::string("bind select session id failed: ") + errorMessage // 组合错误信息
        );
    }
     const int stepResult = ::sqlite3_step(statement); // 执行查询并移动到第一行结果

    if (stepResult == SQLITE_DONE) { // 没有找到匹配的数据
        const int finalizeResult = ::sqlite3_finalize(statement); // 释放查询语句对象

        if (finalizeResult != SQLITE_OK) { // 检查语句是否正常释放
            throw std::runtime_error( // 抛出清理错误
                std::string("finalize empty select failed: ") + // 添加错误位置
                ::sqlite3_errmsg(database_) // 添加SQLite错误原因
            );
        }

        return std::nullopt; // 正常表示没有查询到记录
    }

     if (stepResult != SQLITE_ROW) { // 既不是无数据，也不是成功读取一行
        const std::string errorMessage = ::sqlite3_errmsg(database_); // 保存查询错误
        ::sqlite3_finalize(statement); // 释放查询语句对象
        throw std::runtime_error( // 抛出查询异常
            std::string("select charging record failed: ") + errorMessage // 组合错误信息
        );
    }

     const unsigned char *sessionText = ::sqlite3_column_text( // 读取第0列session_id
        statement, // 当前结果行
        0 // SELECT结果的第一列，下标从0开始
    );

     if (sessionText == nullptr) { // 数据库中的session_id不应该为空
        ::sqlite3_finalize(statement); // 释放查询语句对象
        throw std::runtime_error("selected session id is null"); // 抛出数据完整性异常
    }

     ChargingRecord record{};
     record.sessionId = reinterpret_cast<const char *>(sessionText); // 把SQLite文本转换成C字符串并复制到std::string

    record.gunId = ::sqlite3_column_int( // 读取第1列gun_id
        statement, // 当前结果行
        1 // SELECT结果的第二列
    );

    record.energyKwh = ::sqlite3_column_double( // 读取第2列energy_kwh
        statement, // 当前结果行
        2 // SELECT结果的第三列
    );

    record.costCents = ::sqlite3_column_double( // 读取第3列cost_cents
        statement, // 当前结果行
        3 // SELECT结果的第四列
    );
     const int finalizeResult = ::sqlite3_finalize(statement); // 读取完成后释放查询语句对象

     if (finalizeResult != SQLITE_OK) { // 检查查询语句是否正常释放
        throw std::runtime_error( // 抛出清理错误
            std::string("finalize select statement failed: ") + // 添加错误位置
            ::sqlite3_errmsg(database_) // 添加SQLite错误原因
        );
    }
    return record;

}
}
