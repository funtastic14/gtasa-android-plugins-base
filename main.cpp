
#include <mod/amlmod.h>
#include <mod/config.h>
#include <mod/logger.h>
#include <plugin-sdk/game_sa/Events.h>
#include <src/logic.h>
#include <src/profile_storage.h>

MYMODCFG(funtastic14.vehicleledsystem, VehicleLEDSystem, 1.0, 0xavion)

ON_MOD_LOAD() {
    logger->SetTag("Vehicle LED System");

    if (VLS::ProfileStorage::Init()) {
        logger->Info("Profile storage initialized");
    } else {
        logger->Info("Profile storage initialization failed");
    }

    Logic::Init();

    logger->Info("Vehicle LED System loaded successfully");

    Events::shutdownRwEvent += Logic::Shutdown;
    Events::initRwEvent += Logic::OnRenderWareInit;
    logger->Info("[VLS-EVENT-DIAG] register shutdownRw list=%p count=%u",
                 static_cast<void *>(&Events::shutdownRwEvent.before.v),
                 static_cast<unsigned int>(Events::shutdownRwEvent.before.v.size()));
    logger->Info("[VLS-EVENT-DIAG] register initRw list=%p count=%u",
                 static_cast<void *>(&Events::initRwEvent.after.v),
                 static_cast<unsigned int>(Events::initRwEvent.after.v.size()));
}
