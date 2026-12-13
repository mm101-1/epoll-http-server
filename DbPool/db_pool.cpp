#include "db_pool.h"
#include <iostream>

DbPool::DbPool(const std::string& host, const std::string& user,
               const std::string& password, const std::string& db,
               int pool_size){
    for(int i =0;i<pool_size;i++){
        MYSQL* conn =mysql_init(nullptr);
        //需要转换为c语言风格字符串 c_str()
        if(!mysql_real_connect(conn, host.c_str(), user.c_str(),
                           password.c_str(), db.c_str(),0,nullptr,0)){
            std::cerr <<"MySQL 连接失败:" <<mysql_errno(conn) <<std::endl;
            mysql_close(conn);
            continue;
        }
        pool_.push(conn);
    }
    
    std::cout << "连接池: " << pool_.size() << " 个连接就绪" << std::endl;
}

//析构
DbPool::~DbPool(){
    while(!pool_.empty()){
        mysql_close(pool_.front());
        pool_.pop();
    }
}

//借连接
MYSQL* DbPool::acquire(){
    //上锁
    std::lock_guard<std::mutex> lock(mtx_);
    if(pool_.empty()) return nullptr;
    MYSQL* conn = pool_.front();
    pool_.pop();
    return conn;
}
//还连接
void DbPool::release(MYSQL* conn){
    std::lock_guard<std::mutex> lock(mtx_);
    pool_.push(conn);
} 