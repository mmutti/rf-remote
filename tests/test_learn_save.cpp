#include "learn/save.h"
#include "test.h"

TEST(to_sub_file_from_capture) {
  learn::Capture key;
  key.kind = learn::Capture::Kind::Key;
  key.code = {sig::Protocol::Came, 0, 12, 0x5A3, 318};
  sig::SubFile came = learn::toSubFile(key);
  CHECK(came.protocol == sig::Protocol::Came);
  CHECK_EQ(came.frequency_hz, uint32_t{433920000});
  CHECK_EQ(came.keys.size(), size_t{1});
  CHECK_EQ(came.keys[0].key, uint64_t{0x5A3});
  CHECK_EQ(came.keys[0].bits, 12);

  learn::Capture raw;
  raw.kind = learn::Capture::Kind::Raw;
  raw.raw = {500, -1000, 500, -9000};
  sig::SubFile file = learn::toSubFile(raw);
  CHECK(file.protocol == sig::Protocol::Raw);
  CHECK_EQ(file.raw, raw.raw);
  CHECK_EQ(file.frequency_hz, uint32_t{433920000});
}

TEST(next_new_name) {
  CHECK_EQ(learn::nextNewName({}), std::string("New 1.sub"));
  CHECK_EQ(learn::nextNewName({"New 1.sub", "new 2.SUB"}), std::string("New 3.sub"));
  CHECK_EQ(learn::nextNewName({"New 2.sub"}), std::string("New 1.sub"));
}

TEST(rename_target) {
  CHECK_EQ(learn::renameTarget("Garage"), std::string("Garage.sub"));
  CHECK_EQ(learn::renameTarget("  Garage.SUB "), std::string("Garage.SUB"));
  CHECK_EQ(learn::renameTarget(""), std::string(""));
}
