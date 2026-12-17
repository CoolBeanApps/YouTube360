#include "UpdateEngine.h"
#include "UpdateHttp.h"
#include <cstring>
#include <iostream>
#include <stdexcept>

using namespace YT360::Update;

struct Interrupted {};

class TestStore : public Store {
  bool interrupt;
public:
  TestStore(const std::string& root, bool cut) : Store(root), interrupt(cut) {}
  void Event(const char* operation, const std::string& path) {
    if (interrupt && std::strcmp(operation, "rename") == 0 &&
        path == "default.xex -> yt360-update/backup/default.xex")
      throw Interrupted();
  }
};

int main(int argc, char** argv) {
  if (argc != 3) return 2;
  const std::string command = argv[1];
  TestStore store(argv[2], command == "interrupt");
  NoProgress progress;
  try {
    if (command == "download") {
      Http http(store, progress);
      Release release = SelectRelease(http.Catalog(1), Developer);
      if (!release.valid) throw std::runtime_error("No matching release.");
      std::string text = http.Metadata(release.manifest);
      Manifest manifest = Manifest::Parse(text, &release);
      http.Download(release.package);
      QueuePackage(store, manifest, text, std::string(64, 'a'));
      PrepareInstaller(store);
    } else if (command == "queue") {
      std::string text = store.Read("yt360-update/manifest.json");
      QueuePackage(store, Manifest::Parse(text), text, std::string(64, 'a'));
      PrepareInstaller(store);
    } else if (command == "install" || command == "interrupt") {
      InstallReady(store, progress);
      FinalizeHelper(store);
    } else if (command == "recover") {
      Recover(store, progress);
    } else {
      return 2;
    }
  } catch (const Interrupted&) {
    return 99;
  } catch (const std::exception& error) {
    std::cerr << error.what() << "\n";
    return 1;
  }
  return 0;
}
