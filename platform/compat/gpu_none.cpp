// Linux test build: no GPU renderer, the game falls back to its software renderer.
#include "ExplorerGpu.h"
struct ExplorerGpu::Impl {};
ExplorerGpu::ExplorerGpu():p(std::make_unique<Impl>()){}
ExplorerGpu::~ExplorerGpu()=default;
bool ExplorerGpu::initialize(HWND,const std::filesystem::path&,unsigned,bool){return false;}
std::vector<unsigned> ExplorerGpu::supportedAntialiasing()const{return {0};}
unsigned ExplorerGpu::setAntialiasing(unsigned){return 0;}
unsigned ExplorerGpu::antialiasing()const{return 0;}
void ExplorerGpu::setTextureFiltering(unsigned){}
unsigned ExplorerGpu::textureFiltering()const{return 0;}
void ExplorerGpu::setVsync(bool){}
void ExplorerGpu::invalidate(){}
HDC ExplorerGpu::begin(unsigned,unsigned,unsigned,unsigned){return nullptr;}
void ExplorerGpu::opaqueFan(const std::vector<unsigned>*,const ExplorerGpuVertex*,unsigned,bool){}
void ExplorerGpu::triangle(const std::vector<unsigned>*,const std::array<ExplorerGpuVertex,3>&,bool,bool,bool){}
void ExplorerGpu::sprite(const std::vector<unsigned>&,unsigned,unsigned,float,float,float,float,bool,float,float,float){}
void ExplorerGpu::damageFlash(float){}
void ExplorerGpu::setCrt(bool){}
void ExplorerGpu::setBrightness(float){}
void ExplorerGpu::setFogScale(float){}
void ExplorerGpu::setGrade(const unsigned char*,bool){}
void ExplorerGpu::hudSprite(const std::vector<unsigned>&,unsigned,unsigned,float,float,float){}
void ExplorerGpu::hudLayer(const unsigned*,unsigned,unsigned,unsigned){}
void ExplorerGpu::setDepthOfField(float){}
void ExplorerGpu::finish(bool,unsigned){}
void ExplorerGpu::setPhotoFilter(unsigned){}
void ExplorerGpu::screenshot(const std::filesystem::path&){}
const char* ExplorerGpu::name()const{return "none";}
unsigned ExplorerGpu::drawCalls()const{return 0;}
unsigned ExplorerGpu::triangles()const{return 0;}
