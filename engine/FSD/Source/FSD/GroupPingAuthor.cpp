// Generate a local Blueprint that expands each live Scalebramble ping to its own group.
#include "GroupPingAuthor.h"
#include "StockPingTypes.h"

#include "AssetRegistry/AssetRegistryState.h"
#include "Components/MeshComponent.h"
#include "Engine/Blueprint.h"
#include "HAL/FileManager.h"
#include "K2Node_CallArrayFunction.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_EnumEquality.h"
#include "K2Node_Event.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_MacroInstance.h"
#include "K2Node_Self.h"
#include "K2Node_VariableGet.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FSD, "FSD");

namespace
{
// Entry point discovered by DRG's mission mod loader.
constexpr TCHAR InitPackage[] = TEXT("/Game/ScalebrambleGroupPing/InitCave");
// Resample live replicated targets and deaths ten times per second.
constexpr TCHAR SampleInterval[] = TEXT("0.10");
// Stock EOutline::OL_ENEMY, consumed by PP_OutlineColored.
constexpr TCHAR EnemyStencil[] = TEXT("253");

#include "PingGraph.inl"

// Markers can outlive their active outline, including immediately after a player switches targets.
UEdGraphPin* ActivePing(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Target)
{
    auto* HasTarget = Branch(Graph, Exec, Valid(Graph, Target));
    auto* Get = Call(Graph, AActor::StaticClass(), TEXT("GetComponentByClass"), nullptr, Target);
    ClassPin(Get, TEXT("ComponentClass"), UOutlineComponent::StaticClass());
    auto* Outline = Cast(Graph, Out(Get), UOutlineComponent::StaticClass());
    auto* HasOutline = Branch(Graph, Then(HasTarget), Valid(Graph, Outline));
    auto* Equal = Node<UK2Node_EnumEquality>(Graph);
    Equal->AllocateDefaultPins();
    Wire(Read(Graph, TEXT("CurrentOutline"), UOutlineComponent::StaticClass(), Outline), Equal, TEXT("A"));
    Pin(Equal, TEXT("B"))->DefaultValue = StaticEnum<EOutline>()->GetNameByValue(int64(EOutline::OL_ENEMY)).ToString();
    return Then(Branch(Graph, Then(HasOutline), Out(Equal)));
}

// Add the root selected by a replicated marker, resolving a node through its own parent.
UEdGraphPin* CollectRoots(UEdGraph* Graph, UEdGraphPin* Exec)
{
    auto* Loop = Actors(Graph, Exec, ALaserPointerMarker::StaticClass());
    auto* Marker = Cast(Graph, Pin(Loop, TEXT("Array Element")), ALaserPointerMarker::StaticClass());
    auto* Target = Read(Graph, TEXT("LookAtActor"), ALaserPointerMarker::StaticClass(), Marker);
    auto* Root = Cast(Graph, Target, ATentaclePlant::StaticClass());
    auto* HasRoot = Branch(Graph, ActivePing(Graph, Pin(Loop, TEXT("LoopBody")), Target), Valid(Graph, Root));
    ArrayCall(Graph, TEXT("Array_AddUnique"), TEXT("Roots"), Then(HasRoot), Root);

    auto* NodeTarget = Cast(Graph, Target, ATentaclePlantNode::StaticClass());
    auto* IsNode = Branch(Graph, Pin(HasRoot, TEXT("else")), Valid(Graph, NodeTarget));
    auto* Owner = Read(Graph, TEXT("TentaclePlant"), ATentaclePlantNode::StaticClass(), NodeTarget);
    auto* HasOwner = Branch(Graph, Then(IsNode), Valid(Graph, Owner));
    ArrayCall(Graph, TEXT("Array_AddUnique"), TEXT("Roots"), Then(HasOwner), Owner);
    return Pin(Loop, TEXT("Completed"));
}

// Collect visible mesh components only while the owning enemy is alive.
void CollectMeshes(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Actor)
{
    auto* GetHealth = Call(Graph, AActor::StaticClass(), TEXT("GetComponentByClass"), nullptr, Actor);
    ClassPin(GetHealth, TEXT("ComponentClass"), UHealthComponentBase::StaticClass());
    auto* Health = Cast(Graph, Out(GetHealth), UHealthComponentBase::StaticClass());
    auto* HasHealth = Branch(Graph, Exec, Valid(Graph, Health));
    auto* Alive = Out(Call(Graph, UHealthComponentBase::StaticClass(), TEXT("IsAlive"), nullptr, Health));
    auto* Living = Branch(Graph, Then(HasHealth), Alive);
    auto* GetMeshes = Call(Graph, AActor::StaticClass(), TEXT("K2_GetComponentsByClass"), nullptr, Actor);
    ClassPin(GetMeshes, TEXT("ComponentClass"), UMeshComponent::StaticClass());
    auto* Loop = Each(Graph, Then(Living), Out(GetMeshes));
    auto* Mesh = Cast(Graph, Pin(Loop, TEXT("Array Element")), UMeshComponent::StaticClass());
    auto* Visible = Out(Call(Graph, USceneComponent::StaticClass(), TEXT("IsVisible"), nullptr, Mesh));
    auto* Shown = Branch(Graph, Pin(Loop, TEXT("LoopBody")), Visible);
    ArrayCall(Graph, TEXT("Array_AddUnique"), TEXT("Wanted"), Then(Shown), Mesh);
}

// Gather the selected plants and all nodes with a matching replicated parent pointer.
UEdGraphPin* CollectGroup(UEdGraph* Graph, UEdGraphPin* Exec)
{
    auto* Plants = Each(Graph, Exec, Read(Graph, TEXT("Roots")));
    CollectMeshes(Graph, Pin(Plants, TEXT("LoopBody")), Pin(Plants, TEXT("Array Element")));
    auto* Nodes = Actors(Graph, Pin(Plants, TEXT("Completed")), ATentaclePlantNode::StaticClass());
    auto* Member = Cast(Graph, Pin(Nodes, TEXT("Array Element")), ATentaclePlantNode::StaticClass());
    auto* Owner = Read(Graph, TEXT("TentaclePlant"), ATentaclePlantNode::StaticClass(), Member);
    auto* Selected = ArrayCall(Graph, TEXT("Array_Contains"), TEXT("Roots"), nullptr, Owner);
    auto* Included = Branch(Graph, Pin(Nodes, TEXT("LoopBody")), Out(Selected));
    CollectMeshes(Graph, Then(Included), Member);
    return Pin(Nodes, TEXT("Completed"));
}

// Release meshes that left the active groups and restore only the stencil written by the mod.
UEdGraphPin* ReleaseMeshes(UEdGraph* Graph, UEdGraphPin* Exec)
{
    auto* Keys = OwnedCall(Graph, TEXT("Map_Keys"), Exec);
    auto* Loop = Each(Graph, Then(Keys), Pin(Keys, TEXT("Keys")));
    auto* Mesh = Pin(Loop, TEXT("Array Element"));
    auto* Wanted = ArrayCall(Graph, TEXT("Array_Contains"), TEXT("Wanted"), nullptr, Mesh);
    auto* Kept = Branch(Graph, Pin(Loop, TEXT("LoopBody")), Out(Wanted));
    auto* Find = OwnedCall(Graph, TEXT("Map_Find"), nullptr, Mesh);
    auto* Alive = Branch(Graph, Pin(Kept, TEXT("else")), Valid(Graph, Mesh));
    OwnedCall(Graph, TEXT("Map_Remove"), Pin(Alive, TEXT("else")), Mesh);

    auto* Equal = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_IntInt"));
    Wire(Read(Graph, TEXT("CustomDepthStencilValue"), UPrimitiveComponent::StaticClass(), Mesh), Equal, TEXT("A"));
    Pin(Equal, TEXT("B"))->DefaultValue = EnemyStencil;
    auto* SameStencil = Branch(Graph, Then(Alive), Out(Equal));
    auto* Disable = Call(Graph, UPrimitiveComponent::StaticClass(), TEXT("SetRenderCustomDepth"), Then(SameStencil), Mesh);
    Pin(Disable, TEXT("bValue"))->DefaultValue = TEXT("false");
    auto* Restore = Call(Graph, UPrimitiveComponent::StaticClass(), TEXT("SetCustomDepthStencilValue"), Then(Disable), Mesh);
    Wire(Pin(Find, TEXT("Value")), Restore, TEXT("Value"));
    OwnedCall(Graph, TEXT("Map_Remove"), Then(Restore), Mesh);
    OwnedCall(Graph, TEXT("Map_Remove"), Pin(SameStencil, TEXT("else")), Mesh);
    return Pin(Loop, TEXT("Completed"));
}

// Supplement the stock outline without claiming components already using custom depth.
void ApplyMeshes(UEdGraph* Graph, UEdGraphPin* Exec)
{
    auto* Loop = Each(Graph, Exec, Read(Graph, TEXT("Wanted")));
    auto* Mesh = Pin(Loop, TEXT("Array Element"));
    auto* Depth = Read(Graph, TEXT("bRenderCustomDepth"), UPrimitiveComponent::StaticClass(), Mesh);
    auto* StockOutline = Branch(Graph, Pin(Loop, TEXT("LoopBody")), Depth);
    auto* Owned = OwnedCall(Graph, TEXT("Map_Contains"), nullptr, Mesh);
    auto* Tracked = Branch(Graph, Pin(StockOutline, TEXT("else")), Out(Owned));
    auto* Store = OwnedCall(Graph, TEXT("Map_Add"), Pin(Tracked, TEXT("else")), Mesh);
    Wire(Read(Graph, TEXT("CustomDepthStencilValue"), UPrimitiveComponent::StaticClass(), Mesh), Store, TEXT("Value"));

    // Preserve the original stencil if the game briefly clears depth during an active ping.
    for (auto* Entry : { Then(Tracked), Then(Store) })
    {
        auto* Stencil = Call(Graph, UPrimitiveComponent::StaticClass(), TEXT("SetCustomDepthStencilValue"), Entry, Mesh);
        Pin(Stencil, TEXT("Value"))->DefaultValue = EnemyStencil;
        auto* Enable = Call(Graph, UPrimitiveComponent::StaticClass(), TEXT("SetRenderCustomDepth"), Then(Stencil), Mesh);
        Pin(Enable, TEXT("bValue"))->DefaultValue = TEXT("true");
    }
}

// Create an overridden Actor event for the loader lifecycle.
UK2Node_Event* ActorEvent(UEdGraph* Graph, const TCHAR* Name)
{
    auto* Event = Node<UK2Node_Event>(Graph);
    Event->EventReference.SetExternalMember(FName(Name), AActor::StaticClass());
    Event->bOverrideFunction = true;
    Event->AllocateDefaultPins();
    return Event;
}

// Wire the mission initializer, timed sampling and local outline cleanup.
UBlueprint* MakeInitializer()
{
    auto* Blueprint = FKismetEditorUtilities::CreateBlueprint(AActor::StaticClass(), CreatePackage(InitPackage),
        TEXT("InitCave"), BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
    Collection(Blueprint, TEXT("Roots"), ATentaclePlant::StaticClass(), EPinContainerType::Array);
    Collection(Blueprint, TEXT("Wanted"), UMeshComponent::StaticClass(), EPinContainerType::Array);
    Collection(Blueprint, TEXT("Owned"), UMeshComponent::StaticClass(), EPinContainerType::Map);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);

    auto* Graph = Blueprint->UbergraphPages[0];
    auto* Begin = ActorEvent(Graph, TEXT("ReceiveBeginPlay"));
    auto* Dedicated = Out(Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsDedicatedServer")));
    auto* LocalRender = Branch(Graph, Then(Begin), Dedicated);
    auto* Self = Node<UK2Node_Self>(Graph);
    Self->AllocateDefaultPins();
    auto* Timer = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), Pin(LocalRender, TEXT("else")));
    Wire(Pin(Self, TEXT("self")), Timer, TEXT("Object"));
    Pin(Timer, TEXT("FunctionName"))->DefaultValue = TEXT("RefreshScalebramblePing");
    Pin(Timer, TEXT("Time"))->DefaultValue = SampleInterval;
    Pin(Timer, TEXT("bLooping"))->DefaultValue = TEXT("true");

    auto* Refresh = Node<UK2Node_CustomEvent>(Graph);
    Refresh->CustomFunctionName = TEXT("RefreshScalebramblePing");
    Refresh->AllocateDefaultPins();
    auto* Roots = ArrayCall(Graph, TEXT("Array_Clear"), TEXT("Roots"), Then(Refresh));
    auto* Wanted = ArrayCall(Graph, TEXT("Array_Clear"), TEXT("Wanted"), Then(Roots));
    auto* Found = CollectRoots(Graph, Then(Wanted));
    auto* Count = ArrayCall(Graph, TEXT("Array_Length"), TEXT("Roots"));
    auto* Positive = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("Greater_IntInt"));
    Wire(Out(Count), Positive, TEXT("A"));
    auto* HasGroups = Branch(Graph, Found, Out(Positive));
    ApplyMeshes(Graph, ReleaseMeshes(Graph, CollectGroup(Graph, Then(HasGroups))));
    ReleaseMeshes(Graph, Pin(HasGroups, TEXT("else")));

    auto* End = ActorEvent(Graph, TEXT("ReceiveEndPlay"));
    ReleaseMeshes(Graph, Then(ArrayCall(Graph, TEXT("Array_Clear"), TEXT("Wanted"), Then(End))));
    return Blueprint;
}

// Ship only the mod's own startup asset in the registry.
bool FilterRegistry(const FString& Input, const FString& Output)
{
    TUniquePtr<FArchive> Source(IFileManager::Get().CreateFileReader(*Input));
    FAssetRegistryState Registry;
    if (!Source || !Registry.Load(*Source)) { return false; }
    FAssetRegistrySerializationOptions Options;
    Options.bSerializeAssetRegistry = true;
    Options.bSerializePackageData = true;
    Registry.PruneAssetData({ FName(InitPackage) }, {}, Options);
    TUniquePtr<FArchive> Destination(IFileManager::Get().CreateFileWriter(*Output));
    return Destination && Registry.GetNumAssets() > 0 && Registry.Save(*Destination, Options);
}
}

// Compile saved bytecode before packaging, or filter the generated cooked registry.
int32 UGroupPingAuthorCommandlet::Main(const FString& Params)
{
    FString Input;
    FString Output;
    if (FParse::Value(*Params, TEXT("RegistryInput="), Input) && FParse::Value(*Params, TEXT("RegistryOutput="), Output))
    {
        return FilterRegistry(Input, Output) ? 0 : 1;
    }
    auto* Blueprint = MakeInitializer();
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    if (Blueprint->Status == BS_Error) { return 1; }
    const auto Path = FPackageName::LongPackageNameToFilename(InitPackage, FPackageName::GetAssetPackageExtension());
    if (!UPackage::SavePackage(Blueprint->GetOutermost(), Blueprint, RF_Public | RF_Standalone, *Path,
        GError, nullptr, false, true, SAVE_NoError)) { return 1; }
    UE_LOG(LogTemp, Display, TEXT("GROUP_PING_GENERATED %s"), *Path);
    return 0;
}
