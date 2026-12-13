#include "http_parser.h"

// ==================== 构造 ====================
HttpParser::HttpParser()
    : state_(REQUEST_LINE),
    current_line_(),
    content_length_(0),
    body_read_(0)
{}

// ==================== 重置 ====================
void HttpParser::reset(){
    state_ = REQUEST_LINE;
    current_line_.clear();
    content_length_ =0;
    body_read_ = 0;
}

// ==================== 解析请求行 ====================
bool HttpParser::parseRequestLine(HttpRequest& req, const std::string& line){
    size_t pos1 =line.find(' ');           //第一个空格
    size_t pos2 =line.find(' ', pos1 + 1); //第二个空格

    //没找到空格
    if(pos1 == std::string::npos || pos2 == std::string::npos) return false;

    req.method = line.substr(0, pos1);
    req.path = line.substr(pos1 + 1, pos2 - pos1 -1);
    req.version =line.substr(pos2 + 1);

    return true;
}

// ==================== 解析请求头 ====================
bool HttpParser::parseHeaderLine(HttpRequest& req, const std::string& line){
    size_t pos = line.find(':');

     if (pos == std::string::npos) return false;

     std::string key =line.substr(0, pos);
     std::string value =line.substr(pos + 1);
    
     //value前面可能会有空格,必须去除
     if(!value.empty() && value[0] == ' '){
        value.erase(0, 1);
     }

     req.headers[key] = value;
     return true;
}

// ==================== 状态机主循环 ====================
bool HttpParser::parse(HttpRequest& req, const std::string& data){
    for(size_t i =0;i < data.size();i++){
        char ch =data[i];

        switch(state_){

            case REQUEST_LINE:
                if(ch =='\r'){
                    //忽略
                }else if(ch == '\n'){
                    parseRequestLine(req, current_line_);
                    current_line_.clear();
                    state_ =HEADERS;
                }else{
                    current_line_ += ch;
                }
                break;

            case HEADERS:
                if(ch == '\r'){

                }else if(ch =='\n'){
                    //1.current_line_ 是空的 刚结束的这一行是空行 标志着头部部分到此完成
                    if(current_line_.empty()){
                        auto it =req.headers.find("Content-Length");
                        
                        //POST 请求：有正文
                        if(it != req.headers.end()){
                            content_length_ =std::stoi(it->second);//强转为int型
                            state_ =BODY;
                            //读完一行处理一行 不需要clear
                        }else{
                            state_ =COMPLETE;
                            return true;
                            //GET请求 没有正文
                        }
                    }else{
                        parseHeaderLine(req, current_line_);
                        current_line_.clear();
                    }
                }else{
                    current_line_ +=ch;
                }
                break;

            case BODY:
                req.body += ch;
                body_read_++;

                if(body_read_ >= content_length_){
                    state_ = COMPLETE;
                    return true;
                }
                break;
            case COMPLETE:
                return true;
        }
    }
    return false;
}