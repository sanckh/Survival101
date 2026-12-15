#include "Survival101PlayerController.h"
#include "SurvivalPickup.h"
#include "Engine/GameViewportClient.h"
#include "Net/UnrealNetwork.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SurvivalInventory"

void ASurvival101PlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ASurvival101PlayerController, Inventory, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ASurvival101PlayerController, Equipment, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ASurvival101PlayerController, Hotbar, COND_OwnerOnly);
}

int32 ASurvival101PlayerController::UsedBagSpace() const
{
	int32 Used = 0;
	for (const FSurvivalItemStack& Stack : Inventory)
	{
		Used += Stack.Quantity;
	}
	return Used;
}

bool ASurvival101PlayerController::CanFitItem(FName ItemId, int32 Quantity) const
{
	return !ItemId.IsNone() && Quantity > 0 && Quantity <= InventoryCapacity - UsedBagSpace();
}

bool ASurvival101PlayerController::AddInventoryItem(FName ItemId, int32 Quantity)
{
	if (!HasAuthority() || !CanFitItem(ItemId, Quantity))
	{
		return false;
	}
	for (FSurvivalItemStack& Stack : Inventory)
	{
		if (Stack.ItemId == ItemId)
		{
			Stack.Quantity += Quantity;
			return true;
		}
	}
	FSurvivalItemStack& Stack = Inventory.AddDefaulted_GetRef();
	Stack.ItemId = ItemId;
	Stack.Quantity = Quantity;
	return true;
}

bool ASurvival101PlayerController::RemoveInventoryItem(FName ItemId, int32 Quantity)
{
	if (!HasAuthority() || Quantity <= 0)
	{
		return false;
	}
	const int32 Index = Inventory.IndexOfByPredicate([ItemId](const FSurvivalItemStack& Stack)
	{
		return Stack.ItemId == ItemId;
	});
	if (Index == INDEX_NONE || Inventory[Index].Quantity < Quantity)
	{
		return false;
	}
	Inventory[Index].Quantity -= Quantity;
	if (Inventory[Index].Quantity == 0)
	{
		Inventory.RemoveAt(Index);
		for (FName& Id : Equipment) { if (Id == ItemId) Id = NAME_None; }
		for (FName& Id : Hotbar) { if (Id == ItemId) Id = NAME_None; }
	}
	return true;
}

void ASurvival101PlayerController::ClearPickupPrompt()
{
	NearbyPickup.Reset();
	if (PickupPrompt)
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetForPlayer(GetLocalPlayer(), PickupPrompt.ToSharedRef());
		}
		PickupPrompt.Reset();
	}
}

namespace
{
	constexpr float FullNoticeDuration = 2.5f;
	constexpr float FullNoticeFade = 0.6f;
}

void ASurvival101PlayerController::UpdatePickupPrompt(float DeltaTime)
{
	const bool bFull = UsedBagSpace() >= InventoryCapacity;
	if (bFull && !bBagWasFull)
	{
		FullNoticeRemaining = FullNoticeDuration;
	}
	else
	{
		FullNoticeRemaining = bFull ? FMath::Max(0.f, FullNoticeRemaining - DeltaTime) : 0.f;
	}
	bBagWasFull = bFull;
	APawn* Collector = GetPawn();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Collector || ActivePanel != EPanel::Closed || !Viewport || !GetLocalPlayer())
	{
		ClearPickupPrompt();
		return;
	}

	TArray<AActor*> Candidates;
	Collector->GetOverlappingActors(Candidates, ASurvivalPickup::StaticClass());
	ASurvivalPickup* Nearest = nullptr;
	double BestDistance = TNumericLimits<double>::Max();
	for (AActor* Candidate : Candidates)
	{
		ASurvivalPickup* Pickup = Cast<ASurvivalPickup>(Candidate);
		if (IsValid(Pickup) && Collector->GetSquaredDistanceTo(Pickup) < BestDistance && Pickup->CanReach(Collector))
		{
			Nearest = Pickup;
			BestDistance = Collector->GetSquaredDistanceTo(Pickup);
		}
	}
	if ((!Nearest && !bFull) || (bFull && FullNoticeRemaining <= 0.f))
	{
		ClearPickupPrompt();
		// Keep E responsive even after the full notice has faded.
		NearbyPickup = Nearest;
		return;
	}
	// Start a fresh notification even when the final pickup just disappeared.
	static const FName FullTag(TEXT("FullBagPrompt"));
	if (PickupPrompt && (PickupPrompt->GetTag() == FullTag) != bFull)
	{
		ClearPickupPrompt();
	}
	NearbyPickup = Nearest;
	if (PickupPrompt)
	{
		if (bFull)
		{
			PickupPrompt->SetRenderOpacity(FMath::Min(1.f, FullNoticeRemaining / FullNoticeFade));
		}
		return;
	}

	PickupPrompt = SNew(SBox).Tag(bFull ? FullTag : NAME_None)
		.Visibility(EVisibility::HitTestInvisible)
		.HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, AboveHotbar)
		[
			SNew(SBorder).Padding(FMargin(18, 10))
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.012f, 0.022f, 0.024f, 0.94f))
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
				.ColorAndOpacity(bFull ? FLinearColor(1.f, 0.68f, 0.32f) : FLinearColor::White)
				.Text_Lambda([Owner = TWeakObjectPtr<ThisClass>(this), bFull]()
				{
					if (bFull)
					{
						return LOCTEXT("BagFull", "Inventory Full");
					}
					const ASurvivalPickup* Item = Owner.IsValid() ? Owner->NearbyPickup.Get() : nullptr;
					if (!Item)
					{
						return FText::GetEmpty();
					}
					const int32 Space = InventoryCapacity - Owner->UsedBagSpace();
					if (Space < Item->Quantity)
					{
						return FText::Format(LOCTEXT("PartialPickup", "[E]  Pick up {0}  ({1} of {2})"),
							FText::FromName(Item->ItemId), Space, Item->Quantity);
					}
					return FText::Format(LOCTEXT("Pickup", "[E]  Pick up {0}  x{1}"), FText::FromName(Item->ItemId), Item->Quantity);
				})
			]
		];
	Viewport->AddViewportWidgetForPlayer(GetLocalPlayer(), PickupPrompt.ToSharedRef(), 10);
}

void ASurvival101PlayerController::TryPickup()
{
	if (ActivePanel != EPanel::Closed || !NearbyPickup.IsValid()) return;
	if (UsedBagSpace() >= InventoryCapacity)
	{
		FullNoticeRemaining = FullNoticeDuration;
	}
	else
	{
		ServerCollectPickup(NearbyPickup.Get());
	}
}

void ASurvival101PlayerController::ServerCollectPickup_Implementation(ASurvivalPickup* Pickup)
{
	if (!IsValid(Pickup) || !Pickup->CanReach(GetPawn())) return;
	const int32 Taken = FMath::Min(Pickup->Quantity, InventoryCapacity - UsedBagSpace());
	if (AddInventoryItem(Pickup->ItemId, Taken))
	{
		for (FSurvivalItemStack& Stack : Inventory)
		{
			if (Stack.ItemId == Pickup->ItemId && !Stack.PickupClass) Stack.PickupClass = Pickup->GetClass();
		}
		Pickup->Quantity -= Taken;
		if (Pickup->Quantity == 0)
		{
			Pickup->Destroy();
		}
		else
		{
			Pickup->ForceNetUpdate();
		}
	}
}

int32 ASurvival101PlayerController::CountItem(FName ItemId) const
{
	for (const FSurvivalItemStack& Stack : Inventory)
	{
		if (Stack.ItemId == ItemId) return Stack.Quantity;
	}
	return 0;
}

EBagSlot ASurvival101PlayerController::SlotFor(FName ItemId) const
{
	const FBagItemInfo* Info = ItemDetails.Find(ItemId);
	return Info ? Info->Slot : EBagSlot::Hand;
}

FName ASurvival101PlayerController::GetEquippedItem(EBagSlot Slot) const
{
	const int32 Index = static_cast<int32>(Slot);
	return Equipment.IsValidIndex(Index) ? Equipment[Index] : NAME_None;
}

void ASurvival101PlayerController::ServerAssignItem_Implementation(FName ItemId, bool bEquipment, int32 Index)
{
	TArray<FName>& Slots = bEquipment ? Equipment : Hotbar;
	if (!GetPawn() || !Slots.IsValidIndex(Index)) return;
	if (!ItemId.IsNone())
	{
		if (CountItem(ItemId) == 0 || (bEquipment && static_cast<int32>(SlotFor(ItemId)) != Index)) return;
		const int32 Previous = Slots.IndexOfByKey(ItemId);
		if (Previous != INDEX_NONE) Slots[Previous] = Slots[Index];
	}
	Slots[Index] = ItemId;
}

void ASurvival101PlayerController::ServerSwapItems_Implementation(FName First, FName Second)
{
	const int32 A = Inventory.IndexOfByPredicate([First](const auto& Stack) { return Stack.ItemId == First; });
	const int32 B = Inventory.IndexOfByPredicate([Second](const auto& Stack) { return Stack.ItemId == Second; });
	if (A != INDEX_NONE && B != INDEX_NONE) Inventory.Swap(A, B);
}

void ASurvival101PlayerController::UseShortcut(int32 Index)
{
	if (ActivePanel == EPanel::Camera || !Hotbar.IsValidIndex(Index) || Hotbar[Index].IsNone()) return;
	const FName Id = Hotbar[Index];
	const EBagSlot Slot = SlotFor(Id);
	ServerAssignItem(GetEquippedItem(Slot) == Id ? NAME_None : Id, true, static_cast<int32>(Slot));
}

ASurvivalPickup* ASurvival101PlayerController::PlaceItem(FName ItemId, int32 Quantity, TSubclassOf<ASurvivalPickup> PickupClass,
	FVector2D Offset)
{
	APawn* Carrier = GetPawn();
	if (!HasAuthority() || !IsValid(Carrier) || ItemId.IsNone() || Quantity <= 0) return nullptr;

	const FVector Origin = Carrier->GetActorLocation();
	const FRotator Facing(0, GetControlRotation().Yaw, 0);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DropItem), false, Carrier);
	for (const FVector2D& Position : {Offset, FVector2D(65, 0), FVector2D::ZeroVector})
	{
		const FVector Start = Origin + Facing.RotateVector(FVector(Position.X, Position.Y, 0));
		FHitResult Floor;
		if (GetWorld()->LineTraceTestByChannel(Origin, Start, ECC_Visibility, Params) ||
			!GetWorld()->LineTraceSingleByChannel(Floor, Start, Start - FVector(0,0,180), ECC_Visibility, Params) ||
			Floor.ImpactNormal.Z < 0.65f || Cast<APawn>(Floor.GetActor()) ||
			GetWorld()->LineTraceTestByChannel(Origin, Floor.ImpactPoint + FVector(0,0,6), ECC_Visibility, Params))
		{
			continue;
		}

		const FTransform Transform(Facing, Floor.ImpactPoint);
		if (!PickupClass) PickupClass = ASurvivalPickup::StaticClass();
		ASurvivalPickup* Dropped = GetWorld()->SpawnActorDeferred<ASurvivalPickup>(
			PickupClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Dropped) return nullptr;
		Dropped->ItemId = ItemId;
		Dropped->Quantity = Quantity;
		Dropped->FinishSpawning(Transform);
		if (!IsValid(Dropped)) return nullptr;
		if (Dropped->Quantity == Quantity && Dropped->ItemId == ItemId && Dropped->CanReach(Carrier)) return Dropped;
		Dropped->Destroy();
	}
	return nullptr;
}

void ASurvival101PlayerController::ServerDropItem_Implementation(FName ItemId, int32 Quantity)
{
	const FSurvivalItemStack* Stack = Inventory.FindByPredicate([ItemId](const auto& Entry) { return Entry.ItemId == ItemId; });
	if (Stack && Quantity > 0 && Quantity <= Stack->Quantity)
	{
		if (ASurvivalPickup* Dropped = PlaceItem(ItemId, Quantity, Stack->PickupClass))
		{
			if (RemoveInventoryItem(ItemId, Quantity))
			{
				ClientDropResult(true);
				return;
			}
			Dropped->Destroy();
		}
	}
	ClientDropResult(false);
}

void ASurvival101PlayerController::ClientDropResult_Implementation(bool bSuccess)
{
	BagMessage = bSuccess ? FText::GetEmpty() : LOCTEXT("Failed", "Could not drop here. Check the amount or move to clear ground.");
}

void ASurvival101PlayerController::TestPickup()
{
	TestItem(TEXT("Wood"), 1);
}

void ASurvival101PlayerController::TestItem(FName ItemId, int32 Quantity)
{
#if WITH_EDITOR
	if (HasAuthority() && IsLocalController()) PlaceItem(ItemId, Quantity, nullptr);
#endif
}

#undef LOCTEXT_NAMESPACE
