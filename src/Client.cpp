#include <cstdlib>
#include <iostream>
#include <raylib.h>
#include <string.h>
#include <unistd.h>

#include <chrono>
#include <queue>
#include <thread>

#include <sys/types.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>

#define SERVER_PORT 8080

const uint64_t bufferSize = sizeof(uint64_t);
const size_t tickRate = 30;

using namespace std::chrono;

struct SentPacketInfo
{
    uint64_t id;
    time_point<high_resolution_clock> sentAt;
};

struct RecvPacketInfo
{
    uint64_t id;
    duration<double> rtt;
};

class App
{
public:
    App(int argc, char* argv[])
    {
        SetConfigFlags(FLAG_WINDOW_RESIZABLE);
        InitWindow(screenWidth, screenHeight, "PingTest");

        SetTargetFPS(60);

        if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0)
        {
            throw std::runtime_error("Socket creation failed");
        }

        struct timeval read_timeout;
        read_timeout.tv_sec = 0;
        read_timeout.tv_usec = 1000;
        setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &read_timeout, sizeof read_timeout);

        memset(&servAddr, 0, sizeof(servAddr));
        servAddr.sin_family = AF_INET;
        servAddr.sin_port = htons(atoi(argv[2]));

        if(inet_pton(AF_INET, argv[1], &servAddr.sin_addr) <= 0)
        {
            throw std::runtime_error("Invalid ip address");
        }

        senderThread = std::thread(&App::sendPackets, this);
        receiverThread = std::thread(&App::receivePackets, this);
    }

    ~App()
    {
        CloseWindow();

        isRunningMutex.lock();
        isRunning = false;
        isRunningMutex.unlock();

        senderThread.join();
        receiverThread.join();

        close(sockfd);
    }

    void run()
    {
        while (!WindowShouldClose())
        {
            if(IsWindowResized())
            {
                screenWidth = GetScreenWidth();
                screenHeight = GetScreenHeight();
            }
            zoom += GetMouseWheelMove() * 0.25f;
            std::cout << zoom << std::endl;

            // Read all the received packets to the "packets" vector
            recvVecMutex.lock();
            while (!recvPackets.empty())
            {
                packets.push_back(recvPackets.front());
                recvPackets.pop();
            }
            recvVecMutex.unlock();

            BeginDrawing();

            ClearBackground(BLACK);

            drawUi();

            EndDrawing();
        }
    }



private:
    int screenWidth = 1280;
    int screenHeight = 720;
    float zoom = 1.0f;


    bool isRunning = true;
    std::mutex isRunningMutex;

    std::queue<SentPacketInfo> sentPackets;
    std::mutex sentQueueMutex;

    std::queue<RecvPacketInfo> recvPackets;
    std::mutex recvVecMutex;

    std::vector<RecvPacketInfo> packets;

    std::thread senderThread;
    std::thread receiverThread;

    int sockfd;
    struct sockaddr_in servAddr;
    socklen_t addrLen;

    void sendPackets()
    {
        uint64_t counter = 0;

        while (1)
        {
            isRunningMutex.lock();
            if(!isRunning)
                break;
            isRunningMutex.unlock();

            sentQueueMutex.lock();
            SentPacketInfo packetInfo = {.id = counter,
                                         .sentAt = high_resolution_clock::now()};

            sentPackets.push(packetInfo);
            sentQueueMutex.unlock();

            sendto(sockfd, &counter, bufferSize, 0,
                   (const struct sockaddr *)&servAddr, sizeof(servAddr));

            std::this_thread::sleep_for(duration<double>(1.0 / tickRate));

            counter++;
        }

        isRunningMutex.unlock();
    }

    void receivePackets()
    {
        socklen_t addrLen;
        uint64_t receivedId;

        while (1)
        {
            isRunningMutex.lock();
            if(!isRunning)
                break;
            isRunningMutex.unlock();

            addrLen = sizeof(servAddr);
            int n = recvfrom(sockfd, &receivedId, bufferSize, 0,
                             (struct sockaddr *)&servAddr, &addrLen);

            // If recvfrom timeouts, ignore the error
            if(n == -1)
            {
                if(errno == EAGAIN || errno == EWOULDBLOCK)
                    continue;
                else
                    exit(1);
            }

            sentQueueMutex.lock();
            SentPacketInfo frontPacket = sentPackets.front();
            sentQueueMutex.unlock();

            if (frontPacket.id == receivedId)
            {
                sentQueueMutex.lock();
                sentPackets.pop();
                sentQueueMutex.unlock();

                RecvPacketInfo recvPacket = {
                    .id = frontPacket.id,
                    .rtt = duration<double>(high_resolution_clock::now() -
                                                     frontPacket.sentAt)};

                recvVecMutex.lock();
                recvPackets.push(recvPacket);
                recvVecMutex.unlock();
            }
        }

        isRunningMutex.unlock();
    }

    void drawUi()
    {
        for (size_t i = 0; i < packets.size(); i++)
        {
            if(i > 500)
                break;

            const auto &packet = packets[packets.size() - i - 1];
            const double ping = packet.rtt.count();

            const int x = screenWidth - i * 10;
            const int y = screenHeight - ping * screenHeight * zoom;
            const int xSize = 10;
            const int ySize = ping * screenHeight * zoom;

            Color color = {(unsigned char)(ping * 2550.0), 255, 0, 255};

            if (ping >= 0.1)
            {
                color = RED;
            }

            DrawRectangle(x, y, xSize, ySize, color);
        }

        for (size_t i = 0; i <= 4; i++)
        {
            const float ping = (1.0 - (i / 4.0)) / zoom;
            const std::string pingTextHint = std::to_string((int)(ping * 1000));
            DrawText(pingTextHint.c_str(), 10, i * (screenHeight / 4.0), 20, RAYWHITE); 
        }
    }
};

int main(int argc, char* argv[])
{
    if(argc != 3)
    {
        std::cerr << "Wrong amount of command line arguments\n";
        return 1;
    }

    try {
        App app(argc, argv);
        app.run();
    } 
    catch(const std::runtime_error& error)
    {
        std::cerr << error.what() << std::endl;
    };

    return 0;
}
