 # 基于C++17 与 Epoll 的高性能HTTP服务器

本项目是在 Linux 环境下开发的高性能 Web 服务器，支持高并发请求，HTTP 协议解析以及 MySQL 数据查询。

## 技术栈
- 网络模型： Epoll ET + 非阻塞 I/O
- 并发架构： 多线程 + SO_REUSEPORT
- 数据库： MySQL
- 协议解析： 手写HTTP协议状态机解析请求行，支持动态路由

## 编译运行

### 环境要求
- Linux(Ununtu 20.04+)
- g++ 9.0+
- MySQL 8.0+
- libmysqlclient-dev

### 安装依赖

```bash
sudo apt install g++ make libmysqlclient-dev mysql-server -y
```

### 编译

```bash
1. make
2. ./server 8080
```

## 路由接口与说明

- http://127.0.0.1:8080/ : 返回 Welcome 首页
- http://127.0.0.1:8080/hello ：返回Hello World 静态页面
- http://127.0.0.1:8080/index ：返回带有超链接的静态导航页面
- http://127.0.0.1:8080/users ：动态查库，从MySQL连接池获取数据并展示用户列表
