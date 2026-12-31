#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace debugserial_detail {
enum Category : uint8_t { RAW, INFO, DEBUG, SENSOR, PROCESS, WARNING, ERROR, COUNT };
constexpr uint8_t ALL = (1u << COUNT) - 1;
inline const char* name(unsigned c) {
    const char* const names[] = {"RAW","INFO","DEBUG","SENSOR","PROCESS","WARNING","ERROR"};
    return c < COUNT ? names[c] : "?";
}

template<size_t N> class Ring {
    static_assert(N > 0, "Empty ring");
    uint8_t data_[N]{};
    size_t read_ = 0, used_ = 0;
public:
    size_t size() const { return used_; }
    void clear() { read_ = used_ = 0; }
    // Never overwrites old bytes; reject entire write if no room.
    bool push(const uint8_t* p, size_t n) {
        if (n > N - used_) return false;
        if (!n) return true;
        const size_t pos = (read_ + used_) % N;
        const size_t first = n < N - pos ? n : N - pos;
        memcpy(data_ + pos, p, first);
        if (n > first) memcpy(data_, p + first, n - first);
        used_ += n;
        return true;
    }
    size_t peek(uint8_t* p, size_t n) const {
        if (n > used_) n = used_;
        if (!n) return 0;
        const size_t first = n < N - read_ ? n : N - read_;
        memcpy(p, data_ + read_, first);
        if (n > first) memcpy(p + first, data_, n - first);
        return n;
    }
    void consume(size_t n) {
        if (n > used_) n = used_;
        read_ = (read_ + n) % N;
        used_ -= n;
    }
};

enum class Action { Invalid, Help, Status, Set, ResetStats };
struct Command { Action action; uint8_t mask; bool on; };
inline bool space(char c) { return c == ' ' || c == '\t'; }
inline Command parse(char* line) {
    for (char* p=line; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 'a'-'A';
    char* words[3] = {};
    unsigned n = 0;
    for (char* p=line; *p;) {
        while (space(*p)) ++p;
        if (!*p) break;
        if (n == 3) return {Action::Invalid,0,false};
        words[n++] = p;
        while (*p && !space(*p)) ++p;
        if (*p) *p++ = 0;
    }
    if (n==1 && !strcmp(words[0],"HELP")) return {Action::Help,0,false};
    if (n==1 && !strcmp(words[0],"STATUS")) return {Action::Status,0,false};
    if (n==1 && !strcmp(words[0],"RESETSTATS")) return {Action::ResetStats,0,false};
    if (n != 2) return {Action::Invalid,0,false};
    bool on = !strcmp(words[1],"ON");
    if (!on && strcmp(words[1],"OFF")) return {Action::Invalid,0,false};
    uint8_t mask = 0;
    if (!strcmp(words[0],"ALL")) mask=ALL;
    else for (unsigned i=0;i<COUNT;++i) if (!strcmp(words[0],name(i))) mask=1u<<i;
    return {mask ? Action::Set : Action::Invalid,mask,on};
}

// Accept CR, LF or CRLF and fragmented writes. Invalid/oversized input is
// ignored until delimiter (never execute a truncated suffix).
class Lines {
public:
    static constexpr size_t MAX = 64;
    static constexpr size_t DEPTH = 8;
    struct Line { char text[MAX]; };
private:
    Line pending_{};
    Line queue_[DEPTH]{};
    size_t len_=0, head_=0, count_=0;
    bool bad_=false;
public:
    void clear() { len_=head_=count_=0; bad_=false; }
    unsigned feed(const uint8_t* p, size_t n) {
        unsigned dropped=0;
        for (size_t i=0;i<n;++i) {
            uint8_t c=p[i];
            if (c=='\r' || c=='\n') {
                if (bad_) ++dropped;
                else if (len_) {
                    if (count_==DEPTH) ++dropped;
                    else {
                        pending_.text[len_]=0;
                        queue_[(head_+count_)%DEPTH]=pending_;
                        ++count_;
                    }
                }
                bad_=false; len_=0;
            } else if (!bad_) {
                if ((c<32 && c!='\t') || c>126 || len_==MAX-1) bad_=true;
                else pending_.text[len_++]=static_cast<char>(c);
            }
        }
        return dropped;
    }
    bool pop(Line& line) {
        if (!count_) return false;
        line=queue_[head_]; head_=(head_+1)%DEPTH; --count_; return true;
    }
};
}
