#include "connection/connection.h"
#include "event_loop/event_loop.h"
#include "http_parser.h"
#include "DbPool/db_pool.h"

#include <iostream>
#include <thread>
#include <vector>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>

// ==================== 创建监听 socket ====================
int createlisten_fd(int port){
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0){
        perror("socket");
        return -1;
    }
    Eventloop::setNonBlocking(fd);
    int opt =1;
    // 端口复用：重启服务器不报 "Address already in use"
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    // 多线程复用同一端口，内核自动分流连接
    setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));

    struct sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if(::bind(fd, (sockaddr*)&addr, sizeof(addr)) < 0){
        perror("bind");
        close(fd);
        return -1;
    }
    if (listen(fd, 128) < 0) {
        perror("listen"); close(fd); return -1;
    }
    return fd;
}
//只需要socket服务端 客户端浏览器帮忙建好了
int main(int argc, char *argv[]){

    if (argc != 2) {
        std::cerr << "用法: " << argv[0] << " <端口>" << std::endl;
        return 1;
    }
    int port = std::atoi(argv[1]);
    //获取 CPU 是几核的
    unsigned int num_threads = std::thread::hardware_concurrency(); //thread::调用类的静态函数
    if(num_threads == 0) num_threads =4; //保险
    //把线程对象放进数组,主线程等它们结束,不存起来,主线程找不到子线程
    std::cout << "启动 " << num_threads << " 个线程" << std::endl;

    //创建连接池对象
    DbPool db_pool("localhost", "cppserver", "123456", "http_server",4);

    std::vector<std::thread> threads;

    for(unsigned int i = 0;i <num_threads;i++){
        threads.emplace_back([port, &db_pool](){
            int listen_fd = createlisten_fd(port);
            //lambda被std::thread当函数调用,返回void,不能return -1
            if(listen_fd < 0) return;

            Eventloop loop;
            loop.addlistenfd(listen_fd);

            //handleClientData里调用回调函数
            loop.setReadCallback([&loop, &db_pool](Connection*conn, HttpRequest* req){
                // ===== 根据路径决定返回内容 =====  
                std::string body;
                if(req->path == "/"){
                     body = R"(<!DOCTYPE html>
                        <html>
                        <head><title>HTTP Server</title></head>
                        <body style="font-family:Arial; max-width:600px; margin:40px auto;">
                        <h1>Welcome</h1>
                        <hr>
                        <p>状态: <b style="color:green">运行中</b></p>
                        <ul>
                            <li><a href="/index">/index</a> 导航</li>
                        </ul>
                        </body></html>)";
                    } else if(req->path == "/hello"){
                        body = "<h1>Hello World</h1>";
                    } else if(req->path == "/users"){
                        MYSQL* mysql = db_pool.acquire();
                        if(mysql){
                            if(mysql_query(mysql, "SELECT id, name FROM users") == 0) {
                                MYSQL_RES* result = mysql_store_result(mysql);
                                if(result){
                                    body = "<h1>Users</h1><ul>";
                                    MYSQL_ROW row;
                                    while((row = mysql_fetch_row(result))) {
                                        body += "<li>" + std::string(row[1]) + "</li>";
                                    }
                                    body += "</ul>";
                                    mysql_free_result(result);
                                }
                            }
                            db_pool.release(mysql);
                        }else{
                            body = "<h1>数据库繁忙，请稍后重试</h1>";
                        }
                    }else if(req->path == "/index"){
                        body = R"(<h1>导航</h1>
                    <ul>
                        <li><a href="/">首页</a></li>
                        <li><a href="/hello">/hello</a></li>
                        <li><a href="/users">/users</a></li>
                        <li><a href="/index">/index</a></li>
                    </ul>)";
                    }else{
                        body = "<h1>404 Not Found</h1>";
                    }

                std::cout << "收到 " << body.size() << " 字节" <<'\n';
                std::string response = 
                "HTTP/1.1 200 OK\r\n"
                "Content-Type: text/html; charset=utf-8\r\n"
                "Content-Length:" + std::to_string(body.size()) + "\r\n"
                "\r\n" + 
                body;

                conn->write_buffer.append(response);
                loop.sendResponse(conn->fd);

            });

            loop.run();
        });
    }
    for(auto &t : threads) t.join();
    return 0;
}