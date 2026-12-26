
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#include <atomic>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

#pragma comment(lib, "Ws2_32.lib")

static const wchar_t* SERVICE_NAME = L"RFIDLoginService";
static const char* HUB_HOST = "127.0.0.1";
static const unsigned short HUB_PORT = 5050;

static const char* CARD_FILE =
    "C:\\ProgramData\\RFIDLogin\\cards.txt";

static const wchar_t* AUTH_PIPE =
    L"\\\\.\\pipe\\RFIDLoginAuth";

SERVICE_STATUS_HANDLE g_statusHandle = nullptr;
SERVICE_STATUS g_status = {};
HANDLE g_stopEvent = nullptr;

std::atomic<bool> g_running(false);


// ============================================================
// SERVICE STATUS
// ============================================================

void SetServiceState(
    DWORD state,
    DWORD win32ExitCode = NO_ERROR,
    DWORD waitHint = 0
)
{
    g_status.dwServiceType =
        SERVICE_WIN32_OWN_PROCESS;

    g_status.dwCurrentState =
        state;

    g_status.dwWin32ExitCode =
        win32ExitCode;

    g_status.dwWaitHint =
        waitHint;

    g_status.dwControlsAccepted =
        (state == SERVICE_START_PENDING)
        ? 0
        : SERVICE_ACCEPT_STOP |
          SERVICE_ACCEPT_SHUTDOWN;

    SetServiceStatus(
        g_statusHandle,
        &g_status
    );
}


// ============================================================
// CARD AUTHORIZATION
// cards.txt format:
// UID|Name|1
// ============================================================

bool IsCardAuthorized(
    const std::string& scannedUid,
    std::string& cardName
)
{
    std::ifstream file(
        CARD_FILE
    );

    if (!file)
    {
        return false;
    }

    std::string line;

    while (std::getline(file, line))
    {
        if (line.empty())
            continue;

        std::stringstream ss(line);

        std::string uid;
        std::string name;
        std::string enabled;

        if (
            std::getline(ss, uid, '|') &&
            std::getline(ss, name, '|') &&
            std::getline(ss, enabled)
        )
        {
            if (
                uid == scannedUid &&
                enabled == "1"
            )
            {
                cardName = name;

                return true;
            }
        }
    }

    return false;
}


// ============================================================
// SEND AUTH_SUCCESS TO EXISTING CREDENTIAL PROVIDER
//
// Your CSampleCredential already connects to:
// \\.\pipe\RFIDLoginAuth
//
// and waits for:
// AUTH_SUCCESS
// ============================================================

bool SendAuthSuccessToCredentialProvider()
{
    HANDLE pipe =
        CreateNamedPipeW(
            AUTH_PIPE,
            PIPE_ACCESS_OUTBOUND,
            PIPE_TYPE_BYTE |
            PIPE_READMODE_BYTE |
            PIPE_WAIT,
            1,
            128,
            128,
            0,
            nullptr
        );

    if (
        pipe ==
        INVALID_HANDLE_VALUE
    )
    {
        return false;
    }

    BOOL connected =
        ConnectNamedPipe(
            pipe,
            nullptr
        )
        ? TRUE
        : (
            GetLastError() ==
            ERROR_PIPE_CONNECTED
        );

    if (!connected)
    {
        CloseHandle(pipe);

        return false;
    }

    const char message[] =
        "AUTH_SUCCESS";

    DWORD written = 0;

    BOOL ok =
        WriteFile(
            pipe,
            message,
            static_cast<DWORD>(
                sizeof(message) - 1
            ),
            &written,
            nullptr
        );

    FlushFileBuffers(pipe);

    DisconnectNamedPipe(pipe);

    CloseHandle(pipe);

    return (
        ok &&
        written ==
        sizeof(message) - 1
    );
}


// ============================================================
// PARSE HUB RFID EVENT
//
// Expected:
// DATA|rfid|RFID_UID|<TEST_UID>
// ============================================================

bool ExtractRFIDUid(
    const std::string& line,
    std::string& uid
)
{
    const std::string marker =
        "|RFID_UID|";

    size_t pos =
        line.find(marker);

    if (
        pos ==
        std::string::npos
    )
    {
        return false;
    }

    if (
        line.rfind(
            "DATA|",
            0
        ) != 0
    )
    {
        return false;
    }

    uid =
        line.substr(
            pos +
            marker.length()
        );

    while (
        !uid.empty() &&
        (
            uid.back() == '\r' ||
            uid.back() == '\n' ||
            uid.back() == ' '
        )
    )
    {
        uid.pop_back();
    }

    return !uid.empty();
}


// ============================================================
// CONNECT TO ESP32 HUB
// ============================================================

SOCKET ConnectToHub()
{
    SOCKET sock =
        socket(
            AF_INET,
            SOCK_STREAM,
            IPPROTO_TCP
        );

    if (
        sock ==
        INVALID_SOCKET
    )
    {
        return INVALID_SOCKET;
    }

    sockaddr_in address = {};

    address.sin_family =
        AF_INET;

    address.sin_port =
        htons(
            HUB_PORT
        );

    if (
        inet_pton(
            AF_INET,
            HUB_HOST,
            &address.sin_addr
        ) != 1
    )
    {
        closesocket(sock);

        return INVALID_SOCKET;
    }

    if (
        connect(
            sock,
            reinterpret_cast<
                sockaddr*
            >(
                &address
            ),
            sizeof(address)
        ) ==
        SOCKET_ERROR
    )
    {
        closesocket(sock);

        return INVALID_SOCKET;
    }

    // Ask Hub for status.
    const char request[] =
        "GET_STATUS\n";

    send(
        sock,
        request,
        static_cast<int>(
            sizeof(request) - 1
        ),
        0
    );

    return sock;
}


// ============================================================
// HUB LISTENER LOOP
// ============================================================

void HubListenerLoop()
{
    ULONGLONG lastAuthTime = 0;

    std::string lastUid;

    while (
        WaitForSingleObject(
            g_stopEvent,
            0
        ) != WAIT_OBJECT_0
    )
    {
        SOCKET sock =
            ConnectToHub();

        if (
            sock ==
            INVALID_SOCKET
        )
        {
            WaitForSingleObject(
                g_stopEvent,
                1000
            );

            continue;
        }

        std::string pending;

        bool reconnect = false;

        while (
            WaitForSingleObject(
                g_stopEvent,
                0
            ) != WAIT_OBJECT_0
        )
        {
            char buffer[512] = {};

            int received =
                recv(
                    sock,
                    buffer,
                    sizeof(buffer),
                    0
                );

            if (
                received <= 0
            )
            {
                reconnect = true;

                break;
            }

            pending.append(
                buffer,
                received
            );

            size_t newline;

            while (
                (
                    newline =
                    pending.find('\n')
                ) !=
                std::string::npos
            )
            {
                std::string line =
                    pending.substr(
                        0,
                        newline
                    );

                pending.erase(
                    0,
                    newline + 1
                );

                if (
                    !line.empty() &&
                    line.back() == '\r'
                )
                {
                    line.pop_back();
                }

                std::string uid;

                if (
                    !ExtractRFIDUid(
                        line,
                        uid
                    )
                )
                {
                    continue;
                }

                // Prevent repeated scans of the same
                // card from firing login repeatedly.
                ULONGLONG now =
                    GetTickCount64();

                if (
                    uid == lastUid &&
                    now - lastAuthTime <
                    2500
                )
                {
                    continue;
                }

                std::string cardName;

                if (
                    !IsCardAuthorized(
                        uid,
                        cardName
                    )
                )
                {
                    continue;
                }

                lastUid =
                    uid;

                lastAuthTime =
                    now;

                // Do this on a separate thread because
                // ConnectNamedPipe waits for LogonUI's
                // credential provider to connect.
                std::thread(
                    []()
                    {
                        SendAuthSuccessToCredentialProvider();
                    }
                ).detach();
            }
        }

        closesocket(sock);

        if (
            !reconnect
        )
        {
            break;
        }

        WaitForSingleObject(
            g_stopEvent,
            500
        );
    }
}


// ============================================================
// SERVICE CONTROL HANDLER
// ============================================================

DWORD WINAPI ServiceControlHandler(
    DWORD control,
    DWORD,
    LPVOID,
    LPVOID
)
{
    switch (control)
    {
        case SERVICE_CONTROL_STOP:
        case SERVICE_CONTROL_SHUTDOWN:

            if (
                g_status.dwCurrentState ==
                SERVICE_RUNNING
            )
            {
                SetServiceState(
                    SERVICE_STOP_PENDING,
                    NO_ERROR,
                    3000
                );

                if (
                    g_stopEvent != nullptr
                )
                {
                    SetEvent(
                        g_stopEvent
                    );
                }
            }

            return NO_ERROR;

        default:
            return NO_ERROR;
    }
}


// ============================================================
// SERVICE MAIN
// ============================================================

void WINAPI ServiceMain(
    DWORD,
    LPWSTR*
)
{
    g_statusHandle =
        RegisterServiceCtrlHandlerExW(
            SERVICE_NAME,
            ServiceControlHandler,
            nullptr
        );

    if (
        g_statusHandle ==
        nullptr
    )
    {
        return;
    }

    SetServiceState(
        SERVICE_START_PENDING,
        NO_ERROR,
        3000
    );

    g_stopEvent =
        CreateEventW(
            nullptr,
            TRUE,
            FALSE,
            nullptr
        );

    if (
        g_stopEvent ==
        nullptr
    )
    {
        SetServiceState(
            SERVICE_STOPPED,
            GetLastError()
        );

        return;
    }

    WSADATA wsa = {};

    if (
        WSAStartup(
            MAKEWORD(2, 2),
            &wsa
        ) != 0
    )
    {
        CloseHandle(
            g_stopEvent
        );

        g_stopEvent =
            nullptr;

        SetServiceState(
            SERVICE_STOPPED,
            ERROR_SERVICE_SPECIFIC_ERROR
        );

        return;
    }

    g_running = true;

    SetServiceState(
        SERVICE_RUNNING
    );

    std::thread listener(
        HubListenerLoop
    );

    WaitForSingleObject(
        g_stopEvent,
        INFINITE
    );

    g_running = false;

    if (
        listener.joinable()
    )
    {
        listener.join();
    }

    WSACleanup();

    CloseHandle(
        g_stopEvent
    );

    g_stopEvent =
        nullptr;

    SetServiceState(
        SERVICE_STOPPED
    );
}


// ============================================================
// ENTRY POINT
// ============================================================

int wmain()
{
    SERVICE_TABLE_ENTRYW table[] =
    {
        {
            const_cast<LPWSTR>(
                SERVICE_NAME
            ),
            ServiceMain
        },
        {
            nullptr,
            nullptr
        }
    };

    if (
        !StartServiceCtrlDispatcherW(
            table
        )
    )
    {
        return static_cast<int>(
            GetLastError()
        );
    }

    return 0;
}
