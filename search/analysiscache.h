#ifndef ANALYSISCACHE_H
#define ANALYSISCACHE_H

#include "../board/board.h"

// Optional disk-backed cache of symmetric static evaluations. Search bounds
// and moves remain in the transposition table for the current search only.
class AnalysisCache
{
 public:
  explicit AnalysisCache(const std::string& path);
  ~AnalysisCache();

  AnalysisCache(const AnalysisCache&) = delete;
  AnalysisCache& operator=(const AnalysisCache&) = delete;

  bool lookup(hash_t hash, eval_t& eval) const;
  void record(hash_t hash, eval_t eval);

 private:
  struct Data;
  Data* data;
  int fd;
};

#endif
