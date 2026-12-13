#ifndef HTTP_PARSER_H
#define HTTP_PARSER_H

#include <string>
#include <unordered_map>

struct HttpRequest{
    std::string method;
    std::string version;
    std::string path;
    std::unordered_map<std::string, std::string> headers;
    std::string body;

    void clear() {
        method.clear();
        path.clear();
        version.clear();
        headers.clear();
        body.clear();
    }
};

class HttpParser{
public:
    //状态机  
    enum State{
       REQUEST_LINE, //0
       HEADERS,     //1
       BODY,        //2
       COMPLETE     //3 
    };

    HttpParser();
    
    //解析函数
    bool parse(HttpRequest& req, const std::string& data); //data存conn->read_buffer
    void reset();
    State state() const {return state_; }

private:
    State state_;
    std::string current_line_;  // 正在拼的这一行 逐字节读
    int content_length_;        // 正文长度(需要读多少字节 请求中会有)
    int body_read_;             // 正文已经读了多少字节(个数)

    // ---- 请求行解析：按空格切成 method、path、version ----
    bool parseRequestLine(HttpRequest& req, const std::string& line);
    // ---- 请求头解析：按冒号切成 key、value，去掉 value 前的空格 ----
    bool parseHeaderLine(HttpRequest& req, const std::string& line);
};

#endif