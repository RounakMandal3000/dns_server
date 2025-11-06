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
       cout<<"Waiting for data... ("<<counter<<")"<<endl;
       bytesRead = recvfrom(udpSocket, buffer, sizeof(buffer), 0, reinterpret_cast<struct sockaddr*>(&clientAddress), &clientAddrLen);
       if (bytesRead == -1) {
           perror("Error receiving data");
           break;
       }
       
        // Do not treat the received buffer as a C-string (it may contain zeros)
        std::cout << "Received " << bytesRead << " bytes" << std::endl;

        // Parse header from received buffer
        if (bytesRead < static_cast<int>(sizeof(dns_header))) {
            std::cerr << "Packet too small for DNS header" << std::endl;
            continue;
        }
        dns_header received_header;
        memcpy(&received_header, buffer, sizeof(dns_header));

        // Build response header: set QR (response) and copy RD flag
        dns_header Response_header;
        Response_header.id = received_header.id;
        uint16_t recv_flags = ntohs(received_header.flags);
        uint16_t resp_flags = 0x8000; // QR = 1 (response)
        if (recv_flags & 0x0100) resp_flags |= 0x0100; // copy RD
        Response_header.flags = htons(resp_flags);
        Response_header.qdcount = received_header.qdcount;
        Response_header.ancount = htons(0);
        Response_header.nscount = htons(0);
        Response_header.arcount = htons(0);

        // We'll construct the response in a dynamic buffer to avoid UB from stack arrays
        std::vector<char> responseVec;
        responseVec.insert(responseVec.end(), reinterpret_cast<char*>(&Response_header), reinterpret_cast<char*>(&Response_header) + sizeof(Response_header));

        int offset_buffer = sizeof(dns_header);
        int qcount = ntohs(received_header.qdcount);
        cout << "qdcount: " << qcount << endl;

        // Helper: compute how many bytes the question name occupies inwire (consumed from packet)
        auto consumed_name_size = [&](int start)->int{
            int off = start;
            int consumed = 0;
            while (off < bytesRead) {
                unsigned char len = static_cast<unsigned char>(buffer[off]);
                // pointer
                if ((len & 0xC0) == 0xC0) {
                    // pointer is two bytes
                    consumed += 2;
                    break;
                }
                consumed += 1; // label length byte
                if (len == 0) break;
                off += 1 + len;
                consumed += len;
            }
            return consumed;
        };

        for (int i = 0; i < qcount; ++i) {
            if (offset_buffer >= bytesRead) break;
            int name_len = consumed_name_size(offset_buffer);
            if (name_len <= 0 || offset_buffer + name_len + 4 > bytesRead) {
                std::cerr << "Malformed question or truncated packet" << std::endl;
                name_len = std::max(0, std::min(name_len, bytesRead - offset_buffer));
            }

            // Append raw question name bytes (including pointer bytes if present)
            responseVec.insert(responseVec.end(), buffer + offset_buffer, buffer + offset_buffer + name_len);

            // Copy qtype and qclass (4 bytes)
            responseVec.insert(responseVec.end(), buffer + offset_buffer + name_len, buffer + offset_buffer + name_len + sizeof(dns_question));

            offset_buffer += name_len + sizeof(dns_question);
        }

        // Send response (header + questions only, no answers) so resolver can parse the request
        if (sendto(udpSocket, responseVec.data(), static_cast<int>(responseVec.size()), 0, reinterpret_cast<struct sockaddr*>(&clientAddress), sizeof(clientAddress)) == -1) {
            perror("Failed to send response");
        }
   }

   close(udpSocket);

    return 0;
}
