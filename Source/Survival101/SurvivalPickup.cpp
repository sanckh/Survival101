#include "SurvivalPickup.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float PickupReach = 220.f;
}

ASurvivalPickup::ASurvivalPickup()
{
	bReplicates = true;
	SetReplicateMovement(true);
	Proximity = CreateDefaultSubobject<USphereComponent>(TEXT("Proximity"));
	SetRootComponent(Proximity);
	Proximity->InitSphereRadius(PickupReach);
	Proximity->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Proximity->SetCollisionResponseToAllChannels(ECR_Ignore);
	Proximity->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Proximity->SetGenerateOverlapEvents(true);
	Proximity->SetCanEverAffectNavigation(false);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Proximity);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Block(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Mesh->SetStaticMesh(Block.Object);
	Mesh->SetRelativeScale3D(FVector(0.54, 0.18, 0.12));
	Mesh->SetRelativeLocation(FVector(0, 0, 6));
}

void ASurvivalPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASurvivalPickup, ItemId);
	DOREPLIFETIME(ASurvivalPickup, Quantity);
}

bool ASurvivalPickup::CanReach(const APawn* Collector) const
{
	if (!IsValid(Collector) || IsActorBeingDestroyed() || ItemId.IsNone() || Quantity <= 0 ||
		FVector::DistSquared(Collector->GetActorLocation(), GetActorLocation()) > FMath::Square(PickupReach))
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PickupVisibility), false, Collector);
	Params.AddIgnoredActor(this);
	return !GetWorld()->LineTraceTestByChannel(Collector->GetActorLocation(),
		Mesh->Bounds.Origin, ECC_Visibility, Params);
}
