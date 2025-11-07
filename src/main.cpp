#include <iostream>
#include <cstring>
#include <cstdlib>
#include <cerrno>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <bitset>
#include <cstdio>

using namespace std;

struct dns_header{
    uint16_t id = htons(1234);
    uint16_t flags = htons(1<<15);
    uint16_t qdcount = 0;
    uint16_t ancount = 0;
    uint16_t nscount = 0;
    uint16_t arcount = 0;
    // something about little endian and big endian
};

struct dns_question{
    uint16_t qtype = htons(1);
    uint16_t qclass = htons(1);
};

struct dns_rr{
    uint16_t _type = htons(1);
    uint16_t _class = htons(1);
    uint32_t ttl = htonl(60);
    uint16_t rdlength = htons(4);
    uint32_t rdata = htonl(0x7f000001);
};

static bool parseResolverArg(int argc, char* argv[], string &resolver_ip_st, uint16_t &resolver_port) {
    if (argc != 3 || string(argv[1]) != "--resolver") {
        cerr << "Usage: ./your_program --resolver <ip:port>\n";
        return false;
    }
    string resolver = argv[2];
    size_t colonPos = resolver.find(':');
    if (colonPos == string::npos) {
        cerr << "Invalid resolver format. Use <ip:port>\n";
        return false;
    }
    resolver_ip_st = resolver.substr(0, colonPos);
    resolver_port = stoi(resolver.substr(colonPos + 1));
    return true;
}

static int createUdpSocket() {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s == -1) {
        std::cerr << "Socket creation failed: " << strerror(errno) << "..." << std::endl;
    }
    return s;
}

static bool setReusePort(int sock) {
    int reuse = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_REUSEPORT, &reuse, sizeof(reuse)) < 0) {
        std::cerr << "SO_REUSEPORT failed: " << strerror(errno) << std::endl;
        return false;
    }
    return true;
}

static bool bindToPort(int sock, uint16_t port) {
    sockaddr_in serv_addr = { .sin_family = AF_INET,
                              .sin_port = htons(port),
                              .sin_addr = { htonl(INADDR_ANY) },
                            };
    if (bind(sock, reinterpret_cast<struct sockaddr*>(&serv_addr), sizeof(serv_addr)) != 0) {
        std::cerr << "Bind failed: " << strerror(errno) << std::endl;
        return false;
    }
    return true;
}

static void showBytes(const char* buf, int len) {
    for (int j = 0; j < len; j++) {
        printf("%02x ", (unsigned char)buf[j]);
    }
    cout << endl;
}

static void runServerLoop(int udpSocket, int resolver_socket, sockaddr_in &res_addr) {
    int bytesRead;
    char buffer[512];
    struct sockaddr_in clientAddress;
    socklen_t clientAddrLen = sizeof(clientAddress);
    socklen_t resolverAddrLen = sizeof(res_addr);

    int counter = 0;
    while (true) {
       counter++;
       cout<<"Waiting for data... ("<<counter<<")"<<endl;
       bytesRead = recvfrom(udpSocket, buffer, sizeof(buffer), 0, reinterpret_cast<struct sockaddr*>(&clientAddress), &clientAddrLen);
       if (bytesRead == -1) {
           perror("Error receiving data");
           break;
       }

        buffer[bytesRead] = '\0';
        std::cout << "Received " << bytesRead << " bytes: " << buffer << std::endl;
        
        char* buffer_header = new char[sizeof(dns_header)];
        memcpy(buffer_header, buffer, sizeof(dns_header));
        dns_header* received_header = reinterpret_cast<dns_header*>(buffer_header);

        dns_header Response_header;
        Response_header.id = received_header->id;
        Response_header.flags = htons(ntohs(received_header->flags) & 0x7800) | htons(ntohs(received_header->flags) & 0x0100) | htons(((((ntohs(received_header->flags) & 0x7800)>>11) == 0)? 0 : 4) & 0x000f);
        Response_header.qdcount = htons(1);

        char *header = reinterpret_cast<char*>(&Response_header);
        char *question = nullptr;
        char *rr = nullptr;
        int offset_question = 0, offset_rr = 0;
        int offset_buffer = sizeof(dns_header);

        cout<<"Resolver ip: "<<inet_ntoa(res_addr.sin_addr)<<", port: "<<ntohs(res_addr.sin_port)<<endl;
        showBytes(buffer, bytesRead);

        for(int qi=1; qi<=ntohs(received_header->qdcount); qi++){
            char Response_question[] = {
                0x00, 0x01, // QTYPE A
                0x00, 0x01  // QCLASS IN
            };
            char Response_rr[] = {
                0x00, 0x01,             // TYPE A
                0x00, 0x01,             // CLASS IN
                0x00, 0x00, 0x00, 0x3c, // TTL 60
                0x00, 0x04,             // RDLENGTH 4
                0x08, 0x08, 0x08, 0x08  // RDATA
            };
            int size = 0;
            int local_offset = offset_buffer;
            int cnt = 0;
            char *buffer_question_temp = nullptr;
            int local_size = 0;
            while(true){
                if(buffer[local_offset + local_size] == 0x00){
                    size++;
                    break;
                }
                if((unsigned char)(buffer[local_offset + local_size]) == 0xc0 && cnt==0){
                    cnt = 1;
                    local_offset = (buffer[local_offset + local_size] & 0x3F) << 8 | buffer[local_offset + local_size + 1];
                    local_size = 0;
                    continue;
                }
                else{
                    buffer_question_temp = (char*)realloc(buffer_question_temp, size + 1);
                    buffer_question_temp[size] = buffer[local_offset + local_size];
                    size++;
                }
                local_size++;
            }
            char buffer_question[size];
            for(int i=0;i<size;i++)
                buffer_question[i]=buffer_question_temp[i];
            char *question_local = (char*)malloc(size + sizeof(Response_question));
            memcpy(question_local, buffer_question, size);
            memcpy(question_local + size, Response_question, sizeof(Response_question));

            int response_len_local = sizeof(Response_header) + size + sizeof(Response_question);
            char* response_local = (char*)malloc(response_len_local);
            memcpy(response_local, header, sizeof(Response_header));
            memcpy(response_local + sizeof(Response_header), question_local, size + sizeof(Response_question));
            cout<<"HELLO 1"<<endl;
            showBytes(response_local, response_len_local);

            if (sendto(resolver_socket, response_local, response_len_local, 0, reinterpret_cast<struct sockaddr*>(&res_addr), sizeof(res_addr)) == -1) {
                perror("Failed to send response");
            }
            cout<<"HELLO 2"<<endl;

            char buffer_receiver[1024];
            int bytesRead_resolver = recvfrom(resolver_socket, buffer_receiver, sizeof(buffer_receiver), 0, reinterpret_cast<struct sockaddr*>(&res_addr), &resolverAddrLen);
            if(bytesRead_resolver == -1) {
                perror("Error receiving data from resolver");
                break;
            }

            char* buffer_header_receiver = new char[sizeof(dns_header)];
            memcpy(buffer_header_receiver, buffer_receiver, sizeof(dns_header));
            dns_header* received_header_res = reinterpret_cast<dns_header*>(buffer_header_receiver);

            cout<<"HELLO 3 "<<bytesRead_resolver<<endl;
            if(received_header_res->ancount == htons(0)){
                cout << "No answer received from resolver." << endl;
                free(question_local);
                free(response_local);
                free(buffer_question_temp);
                delete[] buffer_header_receiver;
                if(cnt==1) size=2;  // keep original behavior
                offset_buffer += size + sizeof(dns_question);
                continue;
            }
            showBytes(buffer_receiver, bytesRead_resolver);
            cout<<"Bytes read from resolver which are answer: "<<bytesRead_resolver - sizeof(Response_header) - size - sizeof(Response_question)<<endl;
            char* rr_local = (char*)malloc(bytesRead_resolver - sizeof(Response_header) - size - sizeof(Response_question));
            memcpy(rr_local, buffer_receiver + sizeof(Response_header) + size + sizeof(Response_question), bytesRead_resolver - sizeof(Response_header) - size - sizeof(Response_question));
            
            if(qi==1){
                question = question_local;
                rr = rr_local;
                offset_question += size + sizeof(Response_question);
                offset_rr += bytesRead_resolver - sizeof(Response_header) - size - sizeof(Response_question);
            }
            else{
                question = (char*)realloc(question, offset_question + size + sizeof(Response_question));
                rr = (char*)realloc(rr, offset_rr + bytesRead_resolver - sizeof(Response_header) - size - sizeof(Response_question));
                memcpy(question + offset_question, question_local, size + sizeof(Response_question));
                memcpy(rr + offset_rr, rr_local, bytesRead_resolver - sizeof(Response_header) - size - sizeof(Response_question));
                offset_question += size + sizeof(Response_question);
                offset_rr += bytesRead_resolver - sizeof(Response_header) - size - sizeof(Response_question);
            }
            
            if(cnt==1) size=2;  // keep original behavior
            offset_buffer += size + sizeof(dns_question);

            delete[] buffer_header_receiver;
            free(response_local);
            free(buffer_question_temp);
        }

        Response_header.flags = htons(1<<15) | htons(ntohs(received_header->flags) & 0x7800) | htons(ntohs(received_header->flags) & 0x0100) | htons(((((ntohs(received_header->flags) & 0x7800)>>11) == 0)? 0 : 4) & 0x000f);
        
        Response_header.qdcount = received_header->qdcount;
        Response_header.ancount = received_header->qdcount;
        int response_len = sizeof(Response_header) + offset_question + offset_rr;
        char* response = (char*)malloc(response_len);
        memcpy(response, header, sizeof(Response_header));
        memcpy(response + sizeof(Response_header), question, offset_question);
        memcpy(response + sizeof(Response_header) + offset_question, rr, offset_rr);
        showBytes(response, response_len);
       // Send response
       if (sendto(udpSocket, response, response_len, 0, reinterpret_cast<struct sockaddr*>(&clientAddress), sizeof(clientAddress)) == -1) {
           perror("Failed to send response");
       }

       // cleanup for this cycle
       delete[] buffer_header;
       free(response);
       if (question) free(question);
       if (rr) free(rr);
    }
}

int main(int argc, char* argv[]) {
    string resolver_ip_st;
    uint16_t resolver_port = 0;
    if (!parseResolverArg(argc, argv, resolver_ip_st, resolver_port)) {
        return 1;
    }

    sockaddr_in res_addr{};
    res_addr.sin_family = AF_INET;
    res_addr.sin_port = htons(resolver_port);
    if (inet_pton(AF_INET, resolver_ip_st.c_str(), &res_addr.sin_addr) <= 0) {
        cerr << "Invalid resolver IP\n";
        return 1;
    }

    // Flush after every std::cout / std::cerr
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;

    // Disable output buffering
    setbuf(stdout, NULL);

    std::cout << "Logs from your program will appear here!" << std::endl;

    int udpSocket = createUdpSocket();
    if (udpSocket == -1) return 1;

    if (!setReusePort(udpSocket)) return 1;

    if (!bindToPort(udpSocket, 2053)) return 1;

    int resolver_socket = createUdpSocket();
    if (resolver_socket == -1) return 1;

    runServerLoop(udpSocket, resolver_socket, res_addr);

    close(udpSocket);
    close(resolver_socket);

    return 0;
}
