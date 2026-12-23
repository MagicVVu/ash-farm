#include "CharacterAppearanceComponent.h"

#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInterface.h"

UCharacterAppearanceComponent::UCharacterAppearanceComponent()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=false;
}

void UCharacterAppearanceComponent::BeginPlay()
{
    Super::BeginPlay();
    SetLook(Look);
    if (ACharacter* Character=Cast<ACharacter>(GetOwner()))
    {
        LoadFlightLibrary();
        Character->LandedDelegate.AddUniqueDynamic(this, &UCharacterAppearanceComponent::OnFootContact);
    }
}

void UCharacterAppearanceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (ACharacter* Character=Cast<ACharacter>(GetOwner()))
        Character->LandedDelegate.RemoveDynamic(this, &UCharacterAppearanceComponent::OnFootContact);
    if (IsValid(Wind)) Wind->Stop();
    Super::EndPlay(EndPlayReason);
}

void UCharacterAppearanceComponent::ToggleMask()
{
    bMaskVisible=!bMaskVisible;
    ApplyFinishes();
}

void UCharacterAppearanceComponent::BindRider(USkeletalMeshComponent* Rider)
{
    SeatedMesh=Rider;
    ApplyFinishes();
}

void UCharacterAppearanceComponent::ApplyFinishes()
{
    if (!AppearanceMesh) return;
    const int32 Visor=AppearanceMesh->GetMaterialIndex(TEXT("Visor"));
    if (Visor==INDEX_NONE) return;
    // Both components use the same asset. INDEX_NONE bypasses per-section
    // remapping, so the cartridges and straps always switch together.
    for (USkeletalMeshComponent* Mesh : {AppearanceMesh.Get(), SeatedMesh.Get()})
    {
        if (!Mesh) continue;
        if (Mesh!=AppearanceMesh)
        {
            const int32 Jacket=AppearanceMesh->GetMaterialIndex(TEXT("Jacket"));
            if (Jacket!=INDEX_NONE) Mesh->SetMaterial(Jacket,AppearanceMesh->GetMaterial(Jacket));
        }
        for (int32 LOD=0; LOD<Mesh->GetNumLODs(); ++LOD)
            Mesh->ShowMaterialSection(Visor,INDEX_NONE,bMaskVisible,LOD);
    }
}

bool UCharacterAppearanceComponent::SetLook(EGreylineCharacterLook NewLook)
{
    ACharacter* Character=Cast<ACharacter>(GetOwner());
    USkeletalMeshComponent* Driver=Character ? Character->GetMesh() : nullptr;
    if (!Driver || !Driver->GetSkeletalMeshAsset()) return false;

    if (!AppearanceMesh)
    {
        USkeletalMesh* Outfit=LoadObject<USkeletalMesh>(nullptr,
            TEXT("/Game/0_/Survivor/SK_Survivor.SK_Survivor"));
        if (!Outfit || !Outfit->GetSkeleton()) return false;
        // The FBX uses the existing character's bind pose. Keep the animation
        // blueprint, weapon sockets, root motion and capsule on the original rig.
        const auto& Skeleton=Outfit->GetRefSkeleton();
        for (int32 Index=0; Index<Skeleton.GetRawBoneNum(); ++Index)
        {
            const FName Bone=Skeleton.GetBoneName(Index);
            if (Driver->GetBoneIndex(Bone)==INDEX_NONE)
            {
                UE_LOG(LogTemp,Warning,TEXT("Survivor rig missing joint %s on driver"),*Bone.ToString());
                return false;
            }
        }
        AppearanceMesh=NewObject<USkeletalMeshComponent>(Character,TEXT("GreylineCharacterAppearance"));
        AppearanceMesh->SetupAttachment(Driver);
        AppearanceMesh->SetSkeletalMesh(Outfit);
        AppearanceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        AppearanceMesh->SetGenerateOverlapEvents(false);
        AppearanceMesh->SetCanEverAffectNavigation(false);
        AppearanceMesh->SetLeaderPoseComponent(Driver);
        AppearanceMesh->RegisterComponent();
        Driver->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Driver->SetVisibility(false,false);
    }

    // Retain both console look names used by existing maps and captured sequences.
    AppearanceMesh->EmptyOverrideMaterials();
    if (NewLook==EGreylineCharacterLook::SWAT)
    {
        if (UMaterialInterface* Night=LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/0_/Survivor/M_Night.M_Night")))
            AppearanceMesh->SetMaterialByName(TEXT("Jacket"),Night);
    }
    ApplyFinishes();
    Look=NewLook;
    return true;
}
