// Commandlet that authors and cooks the stand-alone group ping Blueprint source asset.
#pragma once

#include "Commandlets/Commandlet.h"
#include "GroupPingAuthor.generated.h"

UCLASS()
class UGroupPingAuthorCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    // Generate InitCave or filter its cooked asset registry.
    virtual int32 Main(const FString& Params) override;
};
