#include <iostream>
#include <thread>
#include <string>
#include <cstring>
#include <array>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>

class chatClient{
private: 
    std::string serverIP_;
    int port_;
    int sock_;
    bool running_;
    std::thread rechieverThread_;
    
    void receiveMessage(){
        std::array<char, 1024> buffer{};
        while(running_){
            int valread =read(sock_,buffer.data(), buffer.size());
            if(valread <= 0){
                std::cout<<"Disconnected from server. \n";
                running_=false;
                break;
            }
            buffer[valread]='\0';
            std::cout<<"[server] : "<<buffer.data()<<"\n";
        }
    }
public:
    chatClient(const std::string &serverIp, int port)
        : serverIP_(serverIp), port_(port), sock_(-1),running_(false){}
    ~chatClient(){
        stop();
    }
    bool connectToServer(){
        sock_ = socket(AF_INET, SOCK_STREAM, 0);
        if (sock_ == -1) {
            perror("Socket creation failed");
            exit(EXIT_FAILURE);
        }

        sockaddr_in serv_addr{};
        serv_addr.sin_family=AF_INET;
        serv_addr.sin_port=htons(port_);
        
        if(inet_pton(AF_INET, serverIP_.c_str(), &serv_addr.sin_addr)<=0){
            perror("invalid address");
            return false;
        }
        if(connect(sock_,(struct sockaddr *)&serv_addr,sizeof(serv_addr))<0){
            perror("connection failed");
            return false;
        }
        std::cout<<"Connected to server "<<serverIP_<<":"<<port_<<"\n";
        running_ =true;

        rechieverThread_=std::thread(&chatClient::receiveMessage, this);
        return true;
    }
    void run(){
    std::thread receiveThread([&]() {
        char buffer[1024];
        while (running_) {
            memset(buffer, 0, sizeof(buffer));
            int valread = read(sock_, buffer, sizeof(buffer));
            if (valread <= 0) {
                std::cout << "Disconnected from server\n";
                running_ = false;
                break;
            }
            std::cout << "\nReceived: " << buffer << std::endl;
            std::cout << "Enter message: ";
            std::cout.flush();
        }
    });


    std::string message;
    while (running_) {
        std::cout << "Enter message: ";
        std::getline(std::cin, message);
        if (message == "/quit") {
            running_ = false;
            break;
        }
        send(sock_, message.c_str(), message.size(), 0);
    }

    receiveThread.join();
    }
    void stop(){
        if(running_){
            running_=false;
            shutdown(sock_, SHUT_RDWR);
            close(sock_);
        }
        if(rechieverThread_.joinable()){
            rechieverThread_.join();
        }
    }
};


int main(){
    chatClient client("127.0.0.1",9090);
    if(client.connectToServer()){
        client.run();
    }
    client.stop();
    return 0;
}