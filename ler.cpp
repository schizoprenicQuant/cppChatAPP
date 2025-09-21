#include <iostream>
#include <vector>
#include <array>
#include <string>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

class ChatServer {
public:
    ChatServer(int port, int maxClients)
        : port_(port), maxClients_(maxClients), server_fd_(-1) {
        client_sockets_.resize(maxClients_, 0);
    }

    ~ChatServer() {
        stop();
    }

    bool start() {
        // Create socket
        server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
        if (server_fd_ == -1) {
            perror("Socket failed");
            return false;
        }

        // Reuse address
        int opt = 1;
        if (setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
            perror("setsockopt failed");
            return false;
        }

        // Bind
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(port_);

        if (bind(server_fd_, reinterpret_cast<struct sockaddr*>(&address), sizeof(address)) < 0) {
            perror("Bind failed");
            return false;
        }

        // Listen
        if (listen(server_fd_, 3) < 0) {
            perror("Listen failed");
            return false;
        }

        std::cout << "Server listening on port " << port_ << "...\n";
        return true;
    }

    void run() {
        fd_set readfds;
        int max_sd;
        sockaddr_in address{};
        socklen_t addrlen = sizeof(address);

        while (true) {
            FD_ZERO(&readfds);
            FD_SET(server_fd_, &readfds);
            max_sd = server_fd_;

            // Add client sockets
            for (int sd : client_sockets_) {
                if (sd > 0) FD_SET(sd, &readfds);
                if (sd > max_sd) max_sd = sd;
            }

            // Wait for activity
            int activity = select(max_sd + 1, &readfds, nullptr, nullptr, nullptr);
            if (activity < 0) {
                perror("Select error");
                break;
            }

            // New connection
            if (FD_ISSET(server_fd_, &readfds)) {
                int new_socket = accept(server_fd_, reinterpret_cast<struct sockaddr*>(&address), &addrlen);
                if (new_socket < 0) {
                    perror("Accept failed");
                    continue;
                }

                std::cout << "New client connected\n";
                addClient(new_socket);
            }

            // Handle IO from clients
            std::array<char, 1024> buffer{};
            for (int &sd : client_sockets_) {
                if (sd > 0 && FD_ISSET(sd, &readfds)) {
                    int valread = read(sd, buffer.data(), buffer.size());
                    if (valread <= 0) {
                        std::cout << "Client disconnected\n";
                        close(sd);
                        sd = 0;
                    } else {
                        buffer[valread] = '\0';
                        std::string msg(buffer.data());
                        broadcast(msg, sd);
                    }
                }
            }
        }
    }

    void stop() {
        if (server_fd_ != -1) {
            close(server_fd_);
            server_fd_ = -1;
        }
        for (int sd : client_sockets_) {
            if (sd > 0) close(sd);
        }
    }

private:
    int port_;
    int maxClients_;
    int server_fd_;
    std::vector<int> client_sockets_;

    void addClient(int socket) {
        for (int &sd : client_sockets_) {
            if (sd == 0) {
                sd = socket;
                return;
            }
        }
        std::cerr << "Max clients reached, rejecting connection.\n";
        close(socket);
    }

    void broadcast(const std::string &msg, int sender_sd) {
        for (int sd : client_sockets_) {
            if (sd > 0 && sd != sender_sd) {
                send(sd, msg.c_str(), msg.size(), 0);
            }
        }
    }
};

int main() {
    ChatServer server(8080, 10);
    if (server.start()) {
        server.run();
    }
    return 0;
}
