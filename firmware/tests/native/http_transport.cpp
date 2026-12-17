#include "network/CooperativeTlsClient.h"
#include "network/HttpBodyReader.h"
#include <cassert>
using namespace micro_radar::network;
struct Input {std::string bytes;size_t pos=0;};
int next(void* raw){auto& in=*static_cast<Input*>(raw);return in.pos<in.bytes.size()?static_cast<unsigned char>(in.bytes[in.pos++]):-1;}
std::string collect(HttpBodyReader& reader){std::string out;int c;while((c=reader.read())>=0)out+=static_cast<char>(c);return out;}
int main(int argc,char** argv){
 assert(argc==2);
 if(std::string(argv[1])=="tls_gaps"){
  ticks=pauses=0;CooperativeTlsClient socket;socket.bytes="QUÉBEC";socket.arrival=7;
  char out[32]{};assert(socket.readBytes(out,socket.bytes.size())==socket.bytes.size());
  assert(std::string(out)==socket.bytes&&pauses>=7&&!socket.stopped);
  assert(socket.readBytes(out,1)==0&&socket.stopped&&ticks>=27);
  ticks=UINT32_MAX-2;pauses=0;CooperativeTlsClient wrap;
  wrap.started=ticks;wrap.arrival=5;wrap.bytes="ok";
  assert(wrap.readBytes(out,2)==2&&std::string(out,2)=="ok"&&pauses>=5);
  ticks=pauses=0;CooperativeTlsClient busy;busy.bytes=std::string(100,'x');busy.readCost=2;
  for(unsigned i=0;i<100;++i)assert(busy.readBytes(out,1)==1);
  assert(pauses>0);
 }else{
  Input plain{"{\"ac\":[]}"};HttpBodyReader direct(next,&plain,false);
  assert(collect(direct)==plain.bytes&&!direct.failed());
  Input chunks{"3;example=yes\r\nQU\xc3\r\n4\r\n\x89" "BEC\r\n0\r\nIgnored-Trailer: value\r\n\r\n"};
  HttpBodyReader decoded(next,&chunks,true);
  assert(collect(decoded)=="QUÉBEC"&&!decoded.failed()&&decoded.read()==-1);
  Input upper{"A\r\n0123456789\r\n0\r\n\r\n"};HttpBodyReader hex(next,&upper,true);
  assert(collect(hex)=="0123456789"&&!hex.failed());
  for(const auto& bad:{"g\r\n","\r\n","1\r\naX\n0\r\n\r\n","2\r\na","100000000\r\n","1\na"}){
   Input source{bad};HttpBodyReader reader(next,&source,true);collect(reader);assert(reader.failed());
  }
 }
}
