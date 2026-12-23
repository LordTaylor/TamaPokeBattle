#pragma once
#include "backup_card.h"

class SdCardFiles : public CardFiles {
public:
  bool ready() override;
  bool makeDir(const char *path) override;
  size_t read(const char *path, uint8_t *out, size_t capacity) override;
  bool write(const char *path, const uint8_t *data, size_t n) override;
  bool rename(const char *from, const char *to) override;
  bool remove(const char *path) override;
};
