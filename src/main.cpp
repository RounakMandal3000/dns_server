#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <bitset>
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

struct dns_response{
    dns_header header;
    dns_question question;
    // more fields to be added later
};

struct dns_rr{
    uint16_t type = htons(1);
    uint16_t _class = htons(1);
    uint32_t ttl = htonl(60);
    uint16_t rdlength = htons(4);
    uint32_t rdata = htonl(0x08080808);
};

int main() {
    // Flush after every std::cout / std::cerr
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;

    // Disable output buffering
    setbuf(stdout, NULL);

    // You can use print statements as follows for debugging, they'll be visible when running tests.
    std::cout << "Logs from your program will appear here!" << std::endl;

      // TODO: Uncomment the code below to pass the first stage
   int udpSocket;
   struct sockaddr_in clientAddress;
//
   udpSocket = socket(AF_INET, SOCK_DGRAM, 0);
   if (udpSocket == -1) {
       std::cerr << "Socket creation failed: " << strerror(errno) << "..." << std::endl;
       return 1;
   }
//
//    // Since the tester restarts your program quite often, setting REUSE_PORT
//    // ensures that we don't run into 'Address already in use' errors
   int reuse = 1;
   if (setsockopt(udpSocket, SOL_SOCKET, SO_REUSEPORT, &reuse, sizeof(reuse)) < 0) {
       std::cerr << "SO_REUSEPORT failed: " << strerror(errno) << std::endl;
       return 1;
   }
//
   sockaddr_in serv_addr = { .sin_family = AF_INET,
                             .sin_port = htons(2053),
                             .sin_addr = { htonl(INADDR_ANY) },
                           };
//
   if (bind(udpSocket, reinterpret_cast<struct sockaddr*>(&serv_addr), sizeof(serv_addr)) != 0) {
       std::cerr << "Bind failed: " << strerror(errno) << std::endl;
       return 1;
   }
//
   int bytesRead;
   char buffer[512];
   socklen_t clientAddrLen = sizeof(clientAddress);
//
   int counter = 0;
   while (true) {
       // Receive data
       counter++;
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
        int size=0;
        while(true){
            if(received_header->qdcount == 0) break;
            if(buffer[sizeof(dns_header)+size] == 0x00){
                size++;
                break;
            }
            size++;
        }
        char *buffer_question = new char[size];
        memcpy(buffer_question, buffer+sizeof(dns_header), size);


        dns_header Response_header;
        dns_question Response_question;
        dns_rr Response_rr;
        Response_header.id = received_header->id;
        Response_header.flags = (Response_header.flags) | htons(ntohs(received_header->flags) & 0x7800) | htons(ntohs(received_header->flags) & 0x0100) | htons(((((ntohs(received_header->flags) & 0x7800)>>11) == 0)? 0 : 4) & 0x000f);
        Response_header.qdcount = htons(1);
        Response_header.ancount = htons(1);
        char *header = reinterpret_cast<char*>(&Response_header);
        char *question = buffer_question;
        char *rr = buffer_question;
        memcpy(question + sizeof(buffer_question), reinterpret_cast<char*>(&Response_question), sizeof(Response_question));
        memcpy(rr + sizeof(buffer_question), reinterpret_cast<char*>(&Response_rr), sizeof(Response_rr));

        char *response = header;
        memcpy(response + sizeof(Response_header), question, sizeof(buffer_question)+sizeof(Response_question));
        memcpy(response + sizeof(Response_header) + sizeof(Response_question) + sizeof(buffer_question), rr, sizeof(Response_rr)+sizeof(buffer_question));

       // Send response
       if (sendto(udpSocket, response, sizeof(Response_header) + sizeof(Response_question) + sizeof(buffer_question) + sizeof(Response_rr) + sizeof(buffer_question), 0, reinterpret_cast<struct sockaddr*>(&clientAddress), sizeof(clientAddress)) == -1) {
           perror("Failed to send response");
       }
   }

   close(udpSocket);

    return 0;
}
