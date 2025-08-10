#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <chrono>
#include <thread>

#define PORT 8080

const size_t bufferSize = sizeof(uint64_t);

int main()
{
    int sockfd;
    char buffer[bufferSize];
    struct sockaddr_in servaddr, cliaddr;
    socklen_t len;

    if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0)
    {
        perror("Socket creation failed...");
        exit(EXIT_FAILURE);
    }

    memset(&servaddr, 0, sizeof(servaddr));
    memset(&cliaddr, 0, sizeof(cliaddr));

    servaddr.sin_family = AF_INET;  // IPv4
    servaddr.sin_addr.s_addr = INADDR_ANY;
    servaddr.sin_port = htons(PORT);

    if (bind(sockfd, (const struct sockaddr *)&servaddr, sizeof(servaddr)) < 0)
    {
        perror("Bind failed...");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    printf("UDP echo server is listening on port %d...\n", PORT);

    while (1)
    {
        len = sizeof(cliaddr);
        int n = recvfrom(sockfd, buffer, bufferSize, 0,
                         (struct sockaddr *)&cliaddr, &len);

        std::this_thread::sleep_for(std::chrono::milliseconds(rand() % 30));

        sendto(sockfd, buffer, bufferSize, 0, (const struct sockaddr *)&cliaddr,
               len);
    }

    close(sockfd);
    return 0;
}
