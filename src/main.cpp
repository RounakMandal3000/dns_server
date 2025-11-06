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
    uint16_t _type = htons(1);
    uint16_t _class = htons(1);
    uint32_t ttl = htonl(60);
    uint16_t rdlength = htons(4);
    uint32_t rdata = htonl(0x7f000001);
    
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

        buffer[bytesRead] = '\0';
        std::cout << "Received " << bytesRead << " bytes: " << buffer << std::endl;
        for (int i = 0; i < bytesRead; ++i) {
            printf("%02x ", (unsigned char)buffer[i]);
        }
        printf("\n");
        char* buffer_header = new char[sizeof(dns_header)];
        memcpy(buffer_header, buffer, sizeof(dns_header));
        dns_header* received_header = reinterpret_cast<dns_header*>(buffer_header);
        dns_header Response_header;
        Response_header.id = received_header->id;
        Response_header.flags = (Response_header.flags) | htons(ntohs(received_header->flags) & 0x7800) | htons(ntohs(received_header->flags) & 0x0100) | htons(((((ntohs(received_header->flags) & 0x7800)>>11) == 0)? 0 : 4) & 0x000f);
        Response_header.qdcount = received_header->qdcount;
        Response_header.ancount = received_header->qdcount;
        char *header = reinterpret_cast<char*>(&Response_header);

        char *question = nullptr;
        char *rr = nullptr;
        int offset_question = 0, offset_rr = 0;
        int offset_buffer = sizeof(dns_header);
        // cout<<"qdcount: "<<ntohs(received_header->qdcount)<<endl;
        // cout<<"ancount: "<<ntohs(received_header->ancount)<<endl;
        
        // for(int i=1;i<=ntohs(received_header->qdcount);i++){
        //     // dns_question Response_question;
        //     // dns_rr Response_rr;
        //     char Response_question[] = {
        //         0x00, 0x01, // QTYPE A
        //         0x00, 0x01  // QCLASS IN
        //     };
        //     char Response_rr[] = {
        //         0x00, 0x01,             // TYPE A
        //         0x00, 0x01,             // CLASS IN
        //         0x00, 0x00, 0x00, 0x3c, // TTL 60
        //         0x00, 0x04,             // RDLENGTH 4
        //         0x7f, 0x00, 0x00, 0x01  // RDATA
        //     };
        //     int size=0;
        //     int local_offset = offset_buffer;
        //     int cnt = 0;
        //     char *buffer_question_temp = nullptr;
        //     int local_size = 0;
        //     while(true){
        //         // printf("%02x \n", (unsigned char)buffer[local_offset+local_size]);
        //         if(buffer[local_offset + local_size] == 0x00){
        //             size++;
        //             break;
        //         }
        //         if((unsigned char)(buffer[local_offset + local_size]) == 0xc0 && cnt==0){
        //             cnt = 1;
        //             local_offset = (buffer[local_offset + local_size] & 0x3F) << 8 | buffer[local_offset + local_size + 1];
        //             local_size = 0;
        //             continue;
        //         }
        //         else{
        //             buffer_question_temp = (char*)realloc(buffer_question_temp, size + 1);
        //             buffer_question_temp[size] = buffer[local_offset + local_size];
        //             size++;
        //             // cout<<"buffer_local "<<buffer_question_temp<<" "<<size<<endl;
        //         }
        //         local_size++;
        //     }
        //     // buffer_question_temp = (char*)realloc(buffer_question_temp, size);
        //     // buffer_question_temp[size] = '\0';
        //     char buffer_question[size];
        //     for(int i=0;i<size;i++)
        //         buffer_question[i]=buffer_question_temp[i];
        //     cout<<"BUFFER: "<<buffer_question<<endl;
        //     char *question_local = buffer_question;
        //     char *rr_local = buffer_question;
        //     memcpy(question_local + sizeof(buffer_question), reinterpret_cast<char*>(&Response_question), sizeof(Response_question));
        //     memcpy(rr_local + sizeof(buffer_question), reinterpret_cast<char*>(&Response_rr), sizeof(Response_rr));
        //     if(i==1){
        //         question = question_local;
        //         rr = rr_local;
        //         for (int ii = 0; ii < size+sizeof(Response_rr); ++ii) {
        //             printf("%02x ", (unsigned char)rr[ii]);
        //         }
        //         cout<<endl;
        //     }
        //     else{
        //         // cout<<"offset_question: "<<offset_question<<endl;
        //         // cout<<"offset_rr: "<<offset_rr<<endl;
        //         question = (char*)realloc(question, size + sizeof(Response_question));
        //         rr = (char*)realloc(rr, size + sizeof(Response_rr));
        //         memcpy(question + offset_question, question_local, sizeof(buffer_question) + sizeof(Response_question));
        //         memcpy(rr + offset_rr, rr_local, sizeof(buffer_question) + sizeof(Response_rr));
        //     }
        //     offset_question += size + sizeof(Response_question);
        //     offset_rr += size + sizeof(Response_rr);
        //     cout<<"RESPONSE QUESTION SIZE: "<<sizeof(Response_question)<<endl;
        //     cout<<"RESPONSE RR SIZE: "<<sizeof(Response_rr)<<endl;

        //     if(cnt==1) size=2;
        //     offset_buffer += size + sizeof(dns_question);
        // }
        // // response = (char*)realloc(response, sizeof(Response_header) + offset_question + offset_rr);
        // cout<<"TOTAL SIZE: "<<sizeof(Response_header) + offset_question + offset_rr<<endl;
        // memcpy(response + sizeof(Response_header), question, offset_question);
        // memcpy(response + sizeof(Response_header) + offset_question, rr, offset_rr);

        char* answer = nullptr;
        int question_len = 0;
        int answer_len = 0;

        for (int qi = 0; qi < ntohs(received_header->qdcount); qi++) {

            // ---- 1) Parse QNAME (handle compression) ----
            int pos = offset_buffer;
            char* qname = nullptr;
            int qname_len = 0;

            while (true) {
                if ((unsigned char)buffer[pos] == 0xc0) {
                    int ptr = ((buffer[pos] & 0x3F) << 8) | (unsigned char)buffer[pos+1];
                    pos = ptr;
                    continue;
                }
                if (buffer[pos] == 0x00) { // end of labels
                    qname = (char*)realloc(qname, qname_len + 1);
                    qname[qname_len++] = 0x00;
                    break;
                }
                qname = (char*)realloc(qname, qname_len + 1);
                qname[qname_len++] = buffer[pos++];
            }

            // move buffer offset past original question section
            offset_buffer += 2 + sizeof(dns_question);

            // ---- 2) Append to Question Section ----
            question = (char*)realloc(question, question_len + qname_len + 4);
            memcpy(question + question_len, qname, qname_len);
            memcpy(question + question_len + qname_len, "\x00\x01\x00\x01", 4); // A / IN
            question_len += qname_len + 4;

            // ---- 3) Append to Answer Section ----
            answer = (char*)realloc(answer, answer_len + qname_len + 14);
            memcpy(answer + answer_len, qname, qname_len);
            memcpy(answer + answer_len + qname_len,
                "\x00\x01\x00\x01"      // TYPE=A CLASS=IN
                "\x00\x00\x00\x3c"      // TTL=60
                "\x00\x04"              // RDLENGTH=4
                "\x7f\x00\x00\x01",     // RDATA=127.0.0.1
                14);
            answer_len += qname_len + 14;

            free(qname);
}

        for (int i = 0; i < sizeof(Response_header) + offset_question + offset_rr; ++i) {
            printf("%02x ", (unsigned char)response[i]);
        }
        printf("\n");
        int response_len = sizeof(Response_header) + question_len + answer_len;
        char* response = (char*)malloc(response_len);

        memcpy(response, &Response_header, sizeof(Response_header));
        memcpy(response + sizeof(Response_header), question, question_len);
        memcpy(response + sizeof(Response_header) + question_len, answer, answer_len);
       // Send response
       if (sendto(udpSocket, response, sizeof(Response_header) + offset_question + offset_rr, 0, reinterpret_cast<struct sockaddr*>(&clientAddress), sizeof(clientAddress)) == -1) {
           perror("Failed to send response");
       }
   }

   close(udpSocket);

    return 0;
}
