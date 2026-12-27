#pragma once
#include <array>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace esphome { namespace govee_h7126 {
struct Command { uint8_t id, tx, rx; };
// Stock SW1.00.12 table at9B80B856; lengths are implicit on the wire.
constexpr Command COMMANDS[] = {
 {0xF0,1,1},{0xF1,1,1},{0xF2,2,2},{0xF3,1,0},{0xF4,1,0},{0xF5,1,1},
 {0xF6,0,0},{0xF7,1,2},{0xF8,1,1},{0x01,1,1},{0x02,1,1},{0x03,0,0},
 {0x04,2,2},{0x05,0,0},{0x06,0,0},{0x07,1,1},{0x08,2,2},{0x09,2,2},
 {0x10,0,1},{0x11,1,1},{0x12,1,1},{0x13,1,1},{0x15,1,3},{0x16,3,3},
 {0x17,1,2},{0x18,2,2},{0x1C,2,2},{0x1D,1,2},{0x1E,1,2}
};
inline const Command *command_info(uint8_t id) {
 for (const auto &c : COMMANDS) if (c.id == id) return &c;
 return nullptr;
}
inline uint8_t checksum(const uint8_t *data, size_t size) {
 uint8_t sum=0; for (size_t i=0;i<size;i++) sum+=data[i]; return sum;
}
inline size_t make_frame(uint8_t command, const uint8_t *payload, size_t size, uint8_t *out) {
 const auto *info=command_info(command);
 if (!info || size != info->tx || (size && !payload)) return 0;
 out[0]=0x55;out[1]=command;
 if (size) std::copy(payload,payload+size,out+2);
 out[size+2]=checksum(out,size+2);
 return size+3;
}
inline std::string version_text(const uint8_t *data) {
 char text[12];
 std::snprintf(text,sizeof(text),"%u.%02u.%02u",unsigned(data[0]&0x3F),unsigned(data[1]>>4),unsigned(data[1]&0x0F));
 return text;
}
class Parser {
 public:
 void reset() { used_=0; }
 bool waiting_for_checksum() const {
  if (used_<2) return false;
  const auto *info=command_info(data_[1]);
  return info && used_==size_t(info->rx)+2;
 }
 template<typename Callback> void feed(uint8_t byte, Callback callback) {
  data_[used_++]=byte;
  while (used_) {
   if (data_[0]!=0xAA) {discard_();continue;}
   if (used_<2) return;
   const auto *info=command_info(data_[1]);
   if (!info) {discard_();continue;}
   const size_t total=info->rx+3;
   if (used_<total) return;
   if (checksum(data_.data(),total-1)!=data_[total-1]) {discard_();continue;}
   callback(data_[1],data_.data()+2,info->rx);
   used_-=total;
   for (size_t i=0;i<used_;i++) data_[i]=data_[i+total];
  }
 }
 protected:
 void discard_() {--used_;for(size_t i=0;i<used_;i++)data_[i]=data_[i+1];}
 std::array<uint8_t,6> data_{};
 size_t used_{0};
};
struct Frame {std::array<uint8_t,6> data{};size_t size{0};};
class TxQueue {
 public:
 size_t free_slots() const {return frames_.size()-count_;}
 bool push(uint8_t command,const uint8_t *data,size_t size) {
  if (count_==frames_.size())return false;
  auto &f=frames_[(head_+count_)%frames_.size()];
  f.size=make_frame(command,data,size,f.data.data());
  if(!f.size)return false;
  ++count_;return true;
 }
 const Frame *ready(uint32_t now) const {
  return count_ && (!sent_ || uint32_t(now-last_sent_)>=100)?&frames_[head_]:nullptr;
 }
 void sent(uint32_t now) {if(!count_)return;head_=(head_+1)%frames_.size();--count_;last_sent_=now;sent_=true;}
 protected:
 std::array<Frame,10> frames_{};
 size_t head_{0},count_{0};uint32_t last_sent_{0};bool sent_{false};
};
} }
