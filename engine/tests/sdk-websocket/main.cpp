// 0: the SDK's IXWebSocket, its headers and its library, is the patched one (engine/cmake/patch-ixwebsocket.cmake). A
// connection closed by one thread keeps its number until its Socket goes, so no other gets it while a thread may read.

#include <iostream>
#include <memory>

#include <sys/socket.h>
#include <unistd.h>

#include <ixwebsocket/IXSocket.h>

int main() {
  int ends[2];
  if (::socketpair(AF_UNIX, SOCK_STREAM, 0, ends) != 0) return 2;
  const auto page = std::make_unique<ix::Socket>(ends[0]);
  page->close();
  const int next = ::socket(AF_UNIX, SOCK_STREAM, 0);
  if (next != ends[0]) return 0;
  std::cerr << "the next connection got the number of one that is closed and still held\n";
  return 1;
}
