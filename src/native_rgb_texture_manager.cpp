#include "native_rgb_texture_manager.h"
#include "profile_storage.h"
#include <mod/logger.h>
#include <mod/texture_loader.h>
#include <plugin-sdk/game_sa/entity/Vehicle.h>
#include <plugin-sdk/game_sa/engine/VehicleModelInfo.h>
#include <plugin-sdk/game_sa/base/Timer.h>
#include <plugin-sdk/renderware/RpAtomic.h>
#include <plugin-sdk/renderware/RpClump.h>
#include <plugin-sdk/renderware/RpGeometry.h>
#include <plugin-sdk/renderware/RpMaterial.h>
#include <plugin-sdk/renderware/RwRaster.h>
#include <plugin-sdk/renderware/RwTexture.h>
#include <plugin-sdk/sdk_callevents.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace VLS { namespace NativeRgbTextureManager { namespace {
struct TexturePair { std::string group; RwTexture* off=nullptr; RwTexture* on=nullptr; };
struct MaterialSwap { RpMaterial* material=nullptr; RwTexture* original=nullptr; };
struct PrepareContext {
    RwTexture* sourceOff=nullptr; RwTexture* customOff=nullptr;
    std::unordered_set<RpMaterial*> seen;
    uint32_t materialsVisited=0, matches=0;
};
struct SetEditableMaterialsEventTag {};
struct ResetEditableMaterialsEventTag {};
static inline CallEvent<SetEditableMaterialsEventTag, EventPhase::Before, void(RpClump*), 0>
g_setEditableMaterialsEvent{EventHooker{EventHooker::EHT_SYM,"_ZN17CVehicleModelInfo20SetEditableMaterialsEP7RpClump",0}};
static inline CallEvent<ResetEditableMaterialsEventTag, EventPhase::After, void(RpClump*), 0>
g_resetEditableMaterialsEvent{EventHooker{EventHooker::EHT_SYM,"_ZN17CVehicleModelInfo22ResetEditableMaterialsEP7RpClump",0}};

static std::unordered_map<int,std::string> g_modelGroups;
static bool g_configLoaded=false, g_renderHooksRegistered=false;
static TexturePair g_loadedPair;
static CVehicle* g_activeVehicle=nullptr;
static RpClump* g_activeClump=nullptr;
static int g_activeModelId=-1;
static std::string g_activeGroup;
static bool g_renderSwapActive=false;
static RpClump* g_renderSwapClump=nullptr;
static RwTexture* g_renderOriginalOff=nullptr;
static RwTexture* g_renderOriginalOn=nullptr;
static std::vector<MaterialSwap> g_renderMaterialSwaps;
static uint32_t g_nextRetryAtMs=0, g_retryCount=0, g_firstAttemptAtMs=0;
static std::string g_diagnosticText, g_lastFailureDetail;
static std::string g_lastWrittenDiagnosticStatus, g_lastWrittenDiagnosticDetail, g_lastWrittenDiagnosticGroup;
static int g_lastWrittenDiagnosticModelId = -1;

static bool RetryWindowOpen(uint32_t now) {
    return g_nextRetryAtMs==0 || static_cast<int32_t>(now-g_nextRetryAtMs)>=0;
}
static void WriteDiagnostic(const std::string& status,const std::string& detail) {
    // Update() runs every game-process frame. Persist only state transitions,
    // not an identical status/detail snapshot on every frame.
    if (status == g_lastWrittenDiagnosticStatus &&
        detail == g_lastWrittenDiagnosticDetail &&
        g_activeModelId == g_lastWrittenDiagnosticModelId &&
        g_activeGroup == g_lastWrittenDiagnosticGroup)
        return;
    char header[2300]; const uint32_t now=CTimer::GetTimeMS();
    const uint32_t elapsed=g_firstAttemptAtMs==0?0:now-g_firstAttemptAtMs;
    const int length=std::snprintf(header,sizeof(header),
        "VLS VEHICLELIGHTS CUSTOM DIAGNOSTIC\nStatus: %s\nElapsed since first attempt: %u ms\nRetry count: %u\nLast update time: %u ms\nActive model: %d\nActive group: %s\nRender hooks registered: %s\nLast render material swaps: %u\nDetail: %s\n",
        status.c_str(),(unsigned)elapsed,(unsigned)g_retryCount,(unsigned)now,g_activeModelId,
        g_activeGroup.empty()?"(none)":g_activeGroup.c_str(),g_renderHooksRegistered?"yes":"no",
        (unsigned)g_renderMaterialSwaps.size(),detail.c_str());
    if(length>0 && (size_t)length<sizeof(header)) {
        g_diagnosticText.assign(header,(size_t)length);
        ProfileStorage::SaveDiagnosticText("native_rgb_texture.txt",g_diagnosticText);
        g_lastWrittenDiagnosticStatus = status;
        g_lastWrittenDiagnosticDetail = detail;
        g_lastWrittenDiagnosticModelId = g_activeModelId;
        g_lastWrittenDiagnosticGroup = g_activeGroup;
    }
}
static bool BeginRetry(uint32_t now,const std::string& status,const std::string& detail) {
    if(g_firstAttemptAtMs==0)g_firstAttemptAtMs=now;
    ++g_retryCount;g_nextRetryAtMs=now+1000;
    WriteDiagnostic(status,g_lastFailureDetail.empty()?detail:g_lastFailureDetail);return false;
}
static std::string Trim(const std::string& value) {
    const size_t first=value.find_first_not_of(" \t\r\n");
    if(first==std::string::npos)return {};
    const size_t last=value.find_last_not_of(" \t\r\n");
    return value.substr(first,last-first+1);
}
static std::string Lower(std::string value) {
    std::transform(value.begin(),value.end(),value.begin(),[](unsigned char c){return (char)std::tolower(c);});
    return value;
}
static bool IsSafeGroupName(const std::string& name) {
    if(name.empty()||name.size()>32)return false;
    for(unsigned char c:name)if(!std::isalnum(c)&&c!='_'&&c!='-')return false;
    return true;
}
static bool ParseModelIds(const std::string& value,const std::string& group) {
    size_t start=0;bool any=false;
    while(start<value.size()) {
        const size_t comma=value.find(',',start),end=comma==std::string::npos?value.size():comma;
        const std::string token=Trim(value.substr(start,end-start));
        if(!token.empty()) {
            char* tail=nullptr;const long modelId=std::strtol(token.c_str(),&tail,10);
            if(tail!=token.c_str()&&*tail=='\0'&&modelId>=0&&modelId<=10000) {
                const int id=(int)modelId;const auto inserted=g_modelGroups.emplace(id,group);
                if(!inserted.second&&inserted.first->second!=group)
                    logger->Error("[VLS] VehicleLights Custom: model %d already belongs to '%s'; ignoring '%s'.",id,inserted.first->second.c_str(),group.c_str());
                else any=true;
            } else logger->Error("[VLS] VehicleLights Custom: invalid model ID '%s' in group '%s'.",token.c_str(),group.c_str());
        }
        if(comma==std::string::npos)break;
        start=comma+1;
    }
    return any;
}
static bool LoadConfigOnce() {
    if(g_configLoaded)return true;
    std::string config,readDiagnostic;
    if(!ProfileStorage::LoadNativeRgbVariantConfig(config,readDiagnostic)) {
        g_lastFailureDetail=readDiagnostic;logger->Error("[VLS] VehicleLights Custom config read failed: %s",readDiagnostic.c_str());
        WriteDiagnostic("CONFIG_READ_FAILED",readDiagnostic);return false;
    }
    std::string currentGroup;size_t lineStart=0;
    while(lineStart<=config.size()) {
        const size_t newline=config.find('\n',lineStart),lineEnd=newline==std::string::npos?config.size():newline;
        std::string line=Trim(config.substr(lineStart,lineEnd-lineStart));
        if(!line.empty()&&line[0]!=';'&&line[0]!='#') {
            if(line.front()=='['&&line.back()==']') {
                currentGroup=Trim(line.substr(1,line.size()-2));
                if(!IsSafeGroupName(currentGroup)){logger->Error("[VLS] VehicleLights Custom: invalid group '%s'.",currentGroup.c_str());currentGroup.clear();}
            } else {
                const size_t equals=line.find('=');
                if(equals!=std::string::npos&&!currentGroup.empty()&&Lower(Trim(line.substr(0,equals)))=="models")
                    ParseModelIds(Trim(line.substr(equals+1)),currentGroup);
            }
        }
        if(newline==std::string::npos)break;
        lineStart=newline+1;
    }
    g_configLoaded=true;
    char detail[320];std::snprintf(detail,sizeof(detail),"%s; parsed model mappings=%u",readDiagnostic.c_str(),(unsigned)g_modelGroups.size());
    logger->Info("[VLS] VehicleLights Custom config: %s",detail);
    WriteDiagnostic(g_modelGroups.empty()?"CONFIG_READ_NO_VALID_MAPPING":"CONFIG_OK",detail);return true;
}
static void ReleasePair(TexturePair& pair) {
    if(pair.off){RwTextureDestroy(pair.off);pair.off=nullptr;}
    if(pair.on){RwTextureDestroy(pair.on);pair.on=nullptr;}
    pair.group.clear();
}
static bool LoadPair(const std::string& group) {
    if(g_loadedPair.group==group&&g_loadedPair.off&&g_loadedPair.on)return true;
    TexturePair next;next.group=group;
    const char* directory=ProfileStorage::GetNativeRgbTexturesDirectory();
    if(!directory){g_lastFailureDetail="ProfileStorage returned no VehicleLights Custom texture directory";WriteDiagnostic("TEXTURE_DIRECTORY_UNAVAILABLE",g_lastFailureDetail);return false;}
    char offPath[512],onPath[512];
    const int offLength=std::snprintf(offPath,sizeof(offPath),"%s/vehiclelights128_%s.png",directory,group.c_str());
    const int onLength=std::snprintf(onPath,sizeof(onPath),"%s/vehiclelightson128_%s.png",directory,group.c_str());
    if(offLength<=0||onLength<=0||(size_t)offLength>=sizeof(offPath)||(size_t)onLength>=sizeof(onPath)){
        g_lastFailureDetail="VehicleLights Custom PNG path exceeded path buffer";WriteDiagnostic("TEXTURE_PATH_TOO_LONG",g_lastFailureDetail);return false;
    }
    logger->Info("[VLS] VehicleLights Custom load: OFF='%s' ON='%s'",offPath,onPath);
    next.off=TextureLoader::LoadTextureFromFile(offPath,"vehiclelights128",512);
    next.on=TextureLoader::LoadTextureFromFile(onPath,"vehiclelightson128",512);
    if(!next.off||!next.on){
        char detail[1100];std::snprintf(detail,sizeof(detail),"group=%s; OFF=%s (%s); ON=%s (%s)",group.c_str(),offPath,next.off?"loaded":"FAILED",onPath,next.on?"loaded":"FAILED");
        g_lastFailureDetail=detail;logger->Error("[VLS] VehicleLights Custom pair incomplete: %s",detail);
        WriteDiagnostic("PNG_LOAD_FAILED",detail);ReleasePair(next);return false;
    }
    RwRaster* offRaster=RwTextureGetRaster(next.off);RwRaster* onRaster=RwTextureGetRaster(next.on);
    if(!offRaster||!onRaster||offRaster->width<=0||offRaster->height<=0||offRaster->width!=onRaster->width||offRaster->height!=onRaster->height||offRaster->width>512||offRaster->height>512){
        char detail[256];std::snprintf(detail,sizeof(detail),"group=%s; OFF=%dx%d; ON=%dx%d; required same dimensions, 1..512 px",group.c_str(),offRaster?offRaster->width:0,offRaster?offRaster->height:0,onRaster?onRaster->width:0,onRaster?onRaster->height:0);
        g_lastFailureDetail=detail;logger->Error("[VLS] VehicleLights Custom dimensions rejected: %s",detail);
        WriteDiagnostic("PNG_DIMENSION_MISMATCH",detail);ReleasePair(next);return false;
    }
    ReleasePair(g_loadedPair);g_loadedPair=std::move(next);
    char detail[256];std::snprintf(detail,sizeof(detail),"group=%s; custom OFF/ON pair loaded; size=%dx%d",group.c_str(),offRaster->width,offRaster->height);
    logger->Info("[VLS] VehicleLights Custom pair loaded: %s",detail);g_lastFailureDetail.clear();WriteDiagnostic("PNG_PAIR_LOADED",detail);return true;
}
static RpAtomic* PrepareAtomic(RpAtomic* atomic,void* data) {
    if(!atomic||!data)return atomic;
    PrepareContext* ctx=(PrepareContext*)data;RpGeometry* geometry=atomic->geometry;
    if(!geometry||!geometry->matList.materials)return atomic;
    const RwInt32 count=std::max<RwInt32>(0,std::min<RwInt32>(geometry->matList.numMaterials,256));
    for(RwInt32 i=0;i<count;++i){
        RpMaterial* material=geometry->matList.materials[i];if(!material)continue;
        ++ctx->materialsVisited;
        if(ctx->seen.find(material)!=ctx->seen.end()||RpMaterialGetTexture(material)!=ctx->sourceOff)continue;
        ctx->seen.insert(material);
        if(RpMaterialSetTexture(material,ctx->customOff)!=nullptr)++ctx->matches;
    }
    return atomic;
}
static void RestoreRenderSwap() {
    if(!g_renderSwapActive)return;
    for(const MaterialSwap& swap:g_renderMaterialSwaps){
        if(!swap.material||!swap.original)continue;
        RwTexture* current=RpMaterialGetTexture(swap.material);
        if(current==g_loadedPair.off||current==g_loadedPair.on)RpMaterialSetTexture(swap.material,swap.original);
    }
    CVehicleModelInfo::ms_pLightsTexture=g_renderOriginalOff;
    CVehicleModelInfo::ms_pLightsOnTexture=g_renderOriginalOn;
    g_renderMaterialSwaps.clear();g_renderSwapClump=nullptr;
    g_renderOriginalOff=nullptr;g_renderOriginalOn=nullptr;g_renderSwapActive=false;
}
static void OnBeforeSetEditableMaterials(RpClump* clump) {
    if(!clump||clump!=g_activeClump||!g_loadedPair.off||!g_loadedPair.on)return;
    if(g_renderSwapActive)RestoreRenderSwap();
    RwTexture* sourceOff=CVehicleModelInfo::ms_pLightsTexture;
    RwTexture* sourceOn=CVehicleModelInfo::ms_pLightsOnTexture;
    if(!sourceOff||!sourceOn||sourceOff==g_loadedPair.off||sourceOff==g_loadedPair.on){
        WriteDiagnostic("ENGINE_MASTER_TEXTURE_POINTER_INVALID","GTA master OFF/ON pointers are null or already custom");return;
    }
    RwRaster* src=RwTextureGetRaster(sourceOff);RwRaster* off=RwTextureGetRaster(g_loadedPair.off);RwRaster* on=RwTextureGetRaster(g_loadedPair.on);
    if(!src||!off||!on||src->width!=off->width||src->height!=off->height||src->width!=on->width||src->height!=on->height){
        char detail[256];std::snprintf(detail,sizeof(detail),"master=%dx%d customOFF=%dx%d customON=%dx%d; all atlases must match",src?src->width:0,src?src->height:0,off?off->width:0,off?off->height:0,on?on->width:0,on?on->height:0);
        WriteDiagnostic("MASTER_ATLAS_DIMENSION_MISMATCH",detail);return;
    }
    if(!RpClumpForAllAtomics||!RpMaterialSetTexture){WriteDiagnostic("RENDERWARE_API_MISSING","RpClumpForAllAtomics or RpMaterialSetTexture unavailable");return;}
    PrepareContext ctx;ctx.sourceOff=sourceOff;ctx.customOff=g_loadedPair.off;
    RpClumpForAllAtomics(clump,PrepareAtomic,&ctx);
    if(ctx.matches==0){
        char detail[200];std::snprintf(detail,sizeof(detail),"selected player clump had no material using GTA master OFF pointer; visited=%u",(unsigned)ctx.materialsVisited);
        WriteDiagnostic("PLAYER_CLUMP_MASTER_OFF_NOT_FOUND",detail);return;
    }
    g_renderOriginalOff=sourceOff;g_renderOriginalOn=sourceOn;g_renderSwapClump=clump;
    g_renderMaterialSwaps.clear();g_renderMaterialSwaps.reserve(ctx.matches);
    struct StoreContext{RwTexture* customOff;RwTexture* sourceOff;std::unordered_set<RpMaterial*> seen;};
    StoreContext store{g_loadedPair.off,sourceOff,{}};
    const auto StoreAtomic=[](RpAtomic* atomic,void* raw)->RpAtomic*{
        if(!atomic||!raw)return atomic;StoreContext* c=(StoreContext*)raw;RpGeometry* geo=atomic->geometry;
        if(!geo||!geo->matList.materials)return atomic;
        const RwInt32 n=std::max<RwInt32>(0,std::min<RwInt32>(geo->matList.numMaterials,256));
        for(RwInt32 i=0;i<n;++i){
            RpMaterial* m=geo->matList.materials[i];if(!m||c->seen.find(m)!=c->seen.end())continue;c->seen.insert(m);
            if(RpMaterialGetTexture(m)==c->customOff)g_renderMaterialSwaps.push_back({m,c->sourceOff});
        }return atomic;
    };
    RpClumpForAllAtomics(clump,StoreAtomic,&store);
    if(g_renderMaterialSwaps.empty()){
        CVehicleModelInfo::ms_pLightsTexture=sourceOff;CVehicleModelInfo::ms_pLightsOnTexture=sourceOn;
        WriteDiagnostic("MATERIAL_SWAP_TRACKING_FAILED","Could not retain material restore records");return;
    }
    CVehicleModelInfo::ms_pLightsTexture=g_loadedPair.off;
    CVehicleModelInfo::ms_pLightsOnTexture=g_loadedPair.on;
    g_renderSwapActive=true;
    char detail[280];std::snprintf(detail,sizeof(detail),"model=%d group=%s; selected player clump materials redirected=%u; GTA native lamp-state selection retained",g_activeModelId,g_activeGroup.c_str(),(unsigned)g_renderMaterialSwaps.size());
    WriteDiagnostic("ENGINE_CUSTOM_PAIR_ACTIVE_FOR_PLAYER_RENDER",detail);
}
static void OnAfterResetEditableMaterials(RpClump* clump) {
    if(g_renderSwapActive&&clump&&clump==g_renderSwapClump)RestoreRenderSwap();
}
static void RegisterRenderHooks() {
    if(g_renderHooksRegistered)return;
    g_setEditableMaterialsEvent.before+=OnBeforeSetEditableMaterials;
    g_resetEditableMaterialsEvent.after+=OnAfterResetEditableMaterials;
    g_renderHooksRegistered=g_setEditableMaterialsEvent.m_pOriginalFunc!=nullptr&&g_resetEditableMaterialsEvent.m_pOriginalFunc!=nullptr;
    if(g_renderHooksRegistered)logger->Info("[VLS] VehicleLights Custom hooked GTA SetEditableMaterials/ResetEditableMaterials.");
    else{logger->Error("[VLS] VehicleLights Custom failed to hook GTA editable-material render pair.");WriteDiagnostic("ENGINE_RENDER_HOOK_FAILED","SetEditableMaterials and/or ResetEditableMaterials hook did not install");}
}
} // namespace

bool Update(CVehicle* vehicle,int modelId) {
    const uint32_t now=CTimer::GetTimeMS();
    if(!vehicle||modelId<0||!vehicle->m_pRwClump){ResetActiveSelection();return false;}
    if(g_firstAttemptAtMs==0)g_firstAttemptAtMs=now;
    if(!RetryWindowOpen(now))return false;
    RegisterRenderHooks();
    if(!g_renderHooksRegistered)return BeginRetry(now,"ENGINE_RENDER_HOOK_FAILED","Could not hook GTA editable-material setup/reset functions");
    if(!LoadConfigOnce())return BeginRetry(now,"CONFIG_READ_FAILED","See AML log for exact vehicles.ini path and read error");
    const auto mapping=g_modelGroups.find(modelId);
    if(mapping==g_modelGroups.end()){
        char detail[160];std::snprintf(detail,sizeof(detail),"Active model=%d has no entry in vehicles.ini; verify [group] and models= list",modelId);
        g_lastFailureDetail=detail;g_activeVehicle=vehicle;g_activeClump=nullptr;g_activeModelId=modelId;g_activeGroup.clear();
        WriteDiagnostic("MODEL_NOT_MAPPED",detail);g_nextRetryAtMs=now+1000;return false;
    }
    if(g_renderSwapActive)RestoreRenderSwap();
    if(!LoadPair(mapping->second))return BeginRetry(now,"PNG_PAIR_NOT_READY","Custom OFF/ON PNG pair could not be loaded; will retry in 1 second");
    g_activeVehicle=vehicle;g_activeClump=vehicle->m_pRwClump;g_activeModelId=modelId;g_activeGroup=mapping->second;
    g_retryCount=0;g_nextRetryAtMs=0;g_lastFailureDetail.clear();
    char detail[300];std::snprintf(detail,sizeof(detail),"player vehicle selected; model=%d group=%s; waiting for GTA native editable-material render callback",modelId,mapping->second.c_str());
    WriteDiagnostic("PLAYER_CLUMP_READY_WAITING_FOR_ENGINE_RENDER",detail);return true;
}
void ResetActiveSelection(){
    RestoreRenderSwap();g_activeVehicle=nullptr;g_activeClump=nullptr;g_activeModelId=-1;g_activeGroup.clear();
    g_nextRetryAtMs=0;g_retryCount=0;g_firstAttemptAtMs=0;
    g_lastWrittenDiagnosticStatus.clear();
    g_lastWrittenDiagnosticDetail.clear();
    g_lastWrittenDiagnosticGroup.clear();
    g_lastWrittenDiagnosticModelId=-1;
}
void Shutdown(){
    RestoreRenderSwap();ReleasePair(g_loadedPair);g_modelGroups.clear();g_configLoaded=false;ResetActiveSelection();
}
} } // namespace VLS::NativeRgbTextureManager
