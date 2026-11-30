#include "analysiscache.h"

#ifndef _WIN32
#include <fcntl.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
// Bump the version when changing the evaluator, board hash, or file layout.
constexpr uint64_t VERSION = 0x5348415250450001ULL;
constexpr size_t ENTRY_COUNT = 1 << 18;
}

struct AnalysisCache::Data
{
  uint64_t version;
  struct Entry { uint64_t key, value; };
  Entry entries[ENTRY_COUNT];
};

AnalysisCache::AnalysisCache(const std::string& path) : data(NULL), fd(-1)
{
  if(path.empty())
    return;

  fd = open(path.c_str(), O_RDWR | O_CREAT | O_NONBLOCK, 0600);
  if(fd < 0 || flock(fd,LOCK_EX | LOCK_NB) != 0)
    return;

  struct stat status;
  if(fstat(fd,&status) != 0 || !S_ISREG(status.st_mode))
    return;
  if(status.st_size == 0)
  {
    // Write the header first so that a process stopped before resizing leaves
    // a recognizable file that the next process can finish initializing.
    if(write(fd,&VERSION,sizeof(VERSION)) != sizeof(VERSION))
      return;
    status.st_size = sizeof(VERSION);
  }

  uint64_t version;
  if(pread(fd,&version,sizeof(version),0) != sizeof(version) || version != VERSION)
    return;
  if(status.st_size == sizeof(version))
  {
    if(ftruncate(fd,sizeof(Data)) != 0)
      return;
  }
  else if(status.st_size != static_cast<off_t>(sizeof(Data)))
    return;

  void* mapped = mmap(NULL,sizeof(Data),PROT_READ | PROT_WRITE,MAP_SHARED,fd,0);
  if(mapped != MAP_FAILED)
    data = static_cast<Data*>(mapped);
}

AnalysisCache::~AnalysisCache()
{
  if(data != NULL)
    munmap(data,sizeof(Data));
  if(fd >= 0)
    close(fd);
}

bool AnalysisCache::lookup(hash_t hash, eval_t& eval) const
{
  if(data == NULL)
    return false;
  const auto& entry = data->entries[hash & (ENTRY_COUNT - 1)];
  const uint64_t value = __atomic_load_n(&entry.value,__ATOMIC_RELAXED);
  const uint64_t key = __atomic_load_n(&entry.key,__ATOMIC_RELAXED);
  if((value & 0xFFFFFFFF) != 1 || (key ^ value) != hash)
    return false;
  eval = static_cast<int32_t>(value >> 32);
  return true;
}

void AnalysisCache::record(hash_t hash, eval_t eval)
{
  if(data == NULL)
    return;
  auto& entry = data->entries[hash & (ENTRY_COUNT - 1)];
  const uint64_t value = (static_cast<uint64_t>(static_cast<uint32_t>(eval)) << 32) | 1;
  // Use the same XOR check as Sharp's search table to reject torn entries.
  __atomic_store_n(&entry.value,value,__ATOMIC_RELAXED);
  __atomic_store_n(&entry.key,hash ^ value,__ATOMIC_RELAXED);
}

#else

AnalysisCache::AnalysisCache(const std::string&) : data(NULL), fd(-1) {}
AnalysisCache::~AnalysisCache() {}
bool AnalysisCache::lookup(hash_t, eval_t&) const { return false; }
void AnalysisCache::record(hash_t, eval_t) {}

#endif
