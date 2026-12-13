#ifndef DB_POOL_H
#define DB_POOL_H

#include <mysql/mysql.h>
#include <queue>
#include <string>
#include <mutex>
class DbPool{
public:
    //大小默认8
    DbPool(const std::string& host, const std::string& user,
           const std::string& password, const std::string& db,
           int pool_size =8);
    ~DbPool();

    //借连接
    MYSQL* acquire();
    //还连接
    void release(MYSQL* conn);

private:
    std::queue<MYSQL*> pool_;
    std::mutex mtx_;
};

#endif