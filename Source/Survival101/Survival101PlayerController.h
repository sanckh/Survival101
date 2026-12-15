// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Survival101PlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
class UUserWidget;
class ASurvivalPickup;

UENUM(BlueprintType)
enum class EBagSlot : uint8 { Hand, Head, Body, Feet };

USTRUCT(BlueprintType)
struct FBagItemInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Inventory")
	FText Description;

	UPROPERTY(EditAnywhere, Category="Inventory")
	TObjectPtr<class UTexture2D> Icon = nullptr;

	UPROPERTY(EditAnywhere, Category="Inventory")
	EBagSlot Slot = EBagSlot::Hand;
};

USTRUCT(BlueprintType)
struct FSurvivalItemStack
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Inventory")
	FName ItemId;

	UPROPERTY(BlueprintReadOnly, Category="Inventory")
	int32 Quantity = 0;

	UPROPERTY()
	TSubclassOf<ASurvivalPickup> PickupClass;
};

/**
 *  Basic PlayerController class for a third person game
 *  Manages input mappings
 */
UCLASS(abstract)
class ASurvival101PlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASurvival101PlayerController();
	virtual void PlayerTick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Inventory")
	bool AddInventoryItem(FName ItemId, int32 Quantity = 1);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Inventory")
	bool RemoveInventoryItem(FName ItemId, int32 Quantity = 1);

	/** Local editor test helper. Run on the host to place a pickup at your feet. */
	UFUNCTION(Exec)
	void TestPickup();

	UFUNCTION(Exec)
	void TestItem(FName ItemId, int32 Quantity);

	UFUNCTION(BlueprintPure, Category="Inventory")
	FName GetEquippedItem(EBagSlot Slot) const;

private:
	friend class SSurvivalBag;

	UPROPERTY(EditDefaultsOnly, Category="Inventory")
	TMap<FName, FBagItemInfo> ItemDetails;

	UPROPERTY(Replicated)
	TArray<FName> Equipment;

	UPROPERTY(Replicated)
	TArray<FName> Hotbar;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> ShortcutActions;

	TSharedPtr<class SWidget> HotbarWidget;
	static constexpr float HotbarHeight = 56.f;
	static constexpr float HotbarBottom = 14.f;
	static constexpr float AboveHotbar = HotbarHeight + HotbarBottom + 10.f;
	FText BagMessage;
	int32 UsedBagSpace() const;
	int32 CountItem(FName ItemId) const;
	EBagSlot SlotFor(FName ItemId) const;
	void UseShortcut(int32 Index);
	void UpdateHotbar();
	ASurvivalPickup* PlaceItem(FName ItemId, int32 Quantity, TSubclassOf<ASurvivalPickup> PickupClass,
		FVector2D Offset = FVector2D(110, 0));

	UFUNCTION(Server, Reliable)
	void ServerDropItem(FName ItemId, int32 Quantity);

	UFUNCTION(Client, Reliable)
	void ClientDropResult(bool bSuccess);

	UFUNCTION(Server, Reliable)
	void ServerAssignItem(FName ItemId, bool bEquipment, int32 Index);

	UFUNCTION(Server, Reliable)
	void ServerSwapItems(FName First, FName Second);

	UPROPERTY()
	TObjectPtr<class UInputAction> SwapShoulderAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> CameraContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CameraMenuAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InventoryAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PickupAction;

	TWeakObjectPtr<ASurvivalPickup> NearbyPickup;
	TSharedPtr<class SWidget> PickupPrompt;
	float FullNoticeRemaining = 0.f;
	bool bBagWasFull = false;
	void UpdatePickupPrompt(float DeltaTime);
	void ClearPickupPrompt();
	void TryPickup();
	bool CanFitItem(FName ItemId, int32 Quantity) const;

	UFUNCTION(Server, Reliable)
	void ServerCollectPickup(ASurvivalPickup* Pickup);

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Inventory", meta=(AllowPrivateAccess="true"))
	TArray<FSurvivalItemStack> Inventory;

	static constexpr int32 InventoryCapacity = 20;
	enum class EPanel : uint8 { Closed, Camera, Inventory };
	EPanel ActivePanel = EPanel::Closed;
	TSharedPtr<class SWidget> MenuWidget;
	TWeakObjectPtr<APawn> MenuPawn;
	void ToggleInventory();
	void ShowMenu(EPanel Panel);
	void CloseMenu();
	TWeakObjectPtr<class USpringArmComponent> MenuBoom;
	bool bPreviousCursor = false;
	float ShoulderOffset = 60.f;
	void SwapShoulder();
	void ToggleCameraMenu();
	
protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category ="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

};
