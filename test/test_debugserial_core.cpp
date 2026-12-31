#include "DebugCore.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include <deque>
using namespace debugserial_detail;

static void feed(Lines& lines, const char* text, unsigned dropped=0) {
    assert(lines.feed(reinterpret_cast<const uint8_t*>(text),strlen(text)) == dropped);
}
int main() {
    Ring<8> ring;
    const uint8_t a[]={1,2,3,4,5,6};
    uint8_t out[8]={};
    assert(ring.push(a,6));
    assert(!ring.push(a,3) && ring.size()==6);
    assert(ring.peek(out,4)==4 && !memcmp(out,a,4));
    ring.consume(4);
    assert(ring.push(a,6));
    assert(ring.peek(out,8)==8);
    const uint8_t expected[]={5,6,1,2,3,4,5,6};
    assert(!memcmp(out,expected,8));
    ring.clear(); assert(ring.size()==0);
    // Randomized comparison with reference FIFO including wrap and overflow.
    Ring<31> actual;
    std::deque<uint8_t> ref;
    std::mt19937 gen(1234);
    for(unsigned i=0;i<100000;++i) {
        size_t count=gen()%45;
        uint8_t bytes[45];
        for(auto& b:bytes) b=static_cast<uint8_t>(gen());
        switch(gen()%4) {
        case 0: {
            bool fits=ref.size()+count<=31;
            assert(actual.push(bytes,count)==fits);
            if(fits) for(size_t j=0;j<count;++j) ref.push_back(bytes[j]);
            break;
        }
        case 1: {
            size_t n=actual.peek(bytes,count);
            assert(n==(count<ref.size()?count:ref.size()));
            for(size_t j=0;j<n;++j) assert(bytes[j]==ref[j]);
            break;
        }
        case 2:
            actual.consume(count);
            while(count-- && !ref.empty()) ref.pop_front();
            break;
        case 3: actual.clear(); ref.clear(); break;
        }
        assert(actual.size()==ref.size());
    }

    Lines ls; Lines::Line l;
    feed(ls,"se"); assert(!ls.pop(l));
    feed(ls,"nsor off\r\nSTATUS\n");
    assert(ls.pop(l)); auto cmd=parse(l.text);
    assert(cmd.action==Action::Set && cmd.mask==(1u<<SENSOR) && !cmd.on);
    assert(ls.pop(l) && parse(l.text).action==Action::Status);
    assert(!ls.pop(l));
    feed(ls," \tall  ON \rHELP\rRESETSTATS\n");
    assert(ls.pop(l)); cmd=parse(l.text);
    assert(cmd.action==Action::Set && cmd.mask==ALL && cmd.on);
    assert(ls.pop(l) && parse(l.text).action==Action::Help);
    assert(ls.pop(l) && parse(l.text).action==Action::ResetStats);
    feed(ls,"WARNING OFF\nERROR ON\n");
    assert(ls.pop(l)); cmd=parse(l.text);
    assert(cmd.action==Action::Set && cmd.mask==(1u<<WARNING) && !cmd.on);
    assert(ls.pop(l)); cmd=parse(l.text);
    assert(cmd.action==Action::Set && cmd.mask==(1u<<ERROR) && cmd.on);
    feed(ls,"ERROR MAYBE\nDEBUG ON EXTRA\n");
    assert(ls.pop(l) && parse(l.text).action==Action::Invalid);
    assert(ls.pop(l) && parse(l.text).action==Action::Invalid);
    char big[90]; memset(big,'A',sizeof(big)-1); big[sizeof(big)-1]=0;
    feed(ls,big); feed(ls,"ALL OFF\n",1); assert(!ls.pop(l));
    feed(ls,"STATUS\r",0); assert(ls.pop(l));
    for(unsigned i=0;i<Lines::DEPTH;++i) feed(ls,"HELP\n");
    feed(ls,"STATUS\n",1);
    for(unsigned i=0;i<Lines::DEPTH;++i) assert(ls.pop(l));
    assert(!ls.pop(l));
    feed(ls,"ALL ");
    ls.clear(); feed(ls,"OFF\n");
    assert(ls.pop(l) && parse(l.text).action==Action::Invalid);
    puts("PASS: ring FIFO, wrap, overflow, clear; 100000 randomized operations; commands, fragments, CR/LF, overflow, reset");
}
