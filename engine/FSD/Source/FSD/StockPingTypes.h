// Editor declarations for the stock Blueprint API documented by DRG-Modding/FSD-Template.
// The cooked graph resolves these members against the game's existing FSD module.
#pragma once

#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "StockPingTypes.generated.h"

UCLASS(Blueprintable)
class ATentaclePlant : public AActor
{
    GENERATED_BODY()
};

UCLASS(Blueprintable)
class ATentaclePlantNode : public AActor
{
    GENERATED_BODY()
public:
    // Replicated by the stock game, including on the joining client.
    UPROPERTY(BlueprintReadOnly, Transient)
    ATentaclePlant* TentaclePlant = nullptr;
};

UCLASS(Abstract, Blueprintable)
class ALaserPointerMarker : public AActor
{
    GENERATED_BODY()
public:
    // The replicated actor targeted by this live marker.
    UPROPERTY(BlueprintReadOnly, Transient)
    AActor* LookAtActor = nullptr;
};

UCLASS(Abstract, Blueprintable)
class UHealthComponentBase : public UActorComponent
{
    GENERATED_BODY()
public:
    // The placeholder is replaced by the stock health implementation in Shipping.
    UFUNCTION(BlueprintPure)
    bool IsAlive() const { return true; }
};

// Stock stencil IDs used by the base game's outline component.
UENUM(BlueprintType)
enum class EOutline : uint8
{
    OL_NONE,
    OL_FRIENDLY = 251,
    OL_NEUTRAL,
    OL_ENEMY,
    OL_ITEM
};

UCLASS(Blueprintable)
class UOutlineComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    // The base game clears this when the marker's vanilla outline ends.
    UPROPERTY(BlueprintReadOnly, Transient)
    EOutline CurrentOutline = EOutline::OL_NONE;
};
