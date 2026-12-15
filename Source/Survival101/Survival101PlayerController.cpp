// Copyright Epic Games, Inc. All Rights Reserved.


#include "Survival101PlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "Survival101.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "Survival101Character.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

ASurvival101PlayerController::ASurvival101PlayerController()
{
	static ConstructorHelpers::FObjectFinder<UInputAction> Swap(TEXT("/Game/Input/Actions/IA_SwapShoulder.IA_SwapShoulder"));
	SwapShoulderAction = Swap.Object;
	auto DefineItem = [this](FName Id, EBagSlot Slot, const TCHAR* Description)
	{
		FBagItemInfo& Info = ItemDetails.FindOrAdd(Id);
		Info.Slot = Slot;
		Info.Description = FText::FromString(Description);
	};
	DefineItem(TEXT("Wood"), EBagSlot::Hand, TEXT("A piece of timber for building and crafting."));
	DefineItem(TEXT("Stone"), EBagSlot::Hand, TEXT("Rough stone for crafting and construction."));
	DefineItem(TEXT("Fiber"), EBagSlot::Hand, TEXT("Plant strands for making cordage."));
	DefineItem(TEXT("Hat"), EBagSlot::Head, TEXT("A woven hat. Equip on your head."));
	DefineItem(TEXT("Vest"), EBagSlot::Body, TEXT("A lightweight vest. Equip on your body."));
	DefineItem(TEXT("Boots"), EBagSlot::Feet, TEXT("A pair of trail boots. Equip on your feet."));
}

void ASurvival101PlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		Hotbar.SetNum(5);
		Equipment.SetNum(4);
#if WITH_EDITOR
		// One shared set per test world. Nearest-first pickup collects gear before the large wood stack.
		if (UGameplayStatics::GetCurrentLevelName(this, true) == TEXT("Lvl_ThirdPerson"))
		{
			GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				static const FName SpawnedTag(TEXT("Survival101.TestPickupsSpawned"));
				AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
				if (Mode && GetPawn() && !Mode->ActorHasTag(SpawnedTag))
				{
					Mode->Tags.Add(SpawnedTag);
					PlaceItem(TEXT("Hat"), 1, nullptr, FVector2D(80, -45));
					PlaceItem(TEXT("Vest"), 1, nullptr, FVector2D(105, 0));
					PlaceItem(TEXT("Boots"), 1, nullptr, FVector2D(116, 45));
					PlaceItem(TEXT("Wood"), 21, nullptr, FVector2D(165, 0));
				}
			}));
		}
#endif
	}

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogSurvival101, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void ASurvival101PlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent))
			{
				if (!CameraContext)
				{
					CameraContext = NewObject<UInputMappingContext>(this);
					CameraMenuAction = NewObject<UInputAction>(this);
					CameraContext->MapKey(CameraMenuAction, EKeys::C);
					InventoryAction = NewObject<UInputAction>(this);
					CameraContext->MapKey(InventoryAction, EKeys::I);
					PickupAction = NewObject<UInputAction>(this);
					CameraContext->MapKey(PickupAction, EKeys::E);
					for (const FKey& Key : {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five})
					{
						UInputAction* Action = NewObject<UInputAction>(this);
						ShortcutActions.Add(Action);
						CameraContext->MapKey(Action, Key);
					}
					if (SwapShoulderAction)
					{
						CameraContext->MapKey(SwapShoulderAction, EKeys::V);
					}
				}
				Subsystem->AddMappingContext(CameraContext, 1);
				for (int32 Index = 0; Index < ShortcutActions.Num(); ++Index)
				{
					Input->BindAction(ShortcutActions[Index].Get(), ETriggerEvent::Started, this, &ThisClass::UseShortcut, Index);
				}
				if (SwapShoulderAction)
				{
					Input->BindAction(SwapShoulderAction, ETriggerEvent::Started, this, &ThisClass::SwapShoulder);
				}
				Input->BindAction(InventoryAction, ETriggerEvent::Started, this, &ThisClass::ToggleInventory);
				Input->BindAction(PickupAction, ETriggerEvent::Started, this, &ThisClass::TryPickup);
				Input->BindAction(CameraMenuAction, ETriggerEvent::Started, this, &ThisClass::ToggleCameraMenu);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
}

bool ASurvival101PlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void ASurvival101PlayerController::SwapShoulder()
{
	ShoulderOffset *= -1.f;
}

void ASurvival101PlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (IsLocalController())
	{
		UpdatePickupPrompt(DeltaTime);
		UpdateHotbar();
	}
	ASurvival101Character* PlayerCharacter = Cast<ASurvival101Character>(GetPawn());
	USpringArmComponent* Boom = PlayerCharacter ? PlayerCharacter->GetCameraBoom() : nullptr;
	if (MenuWidget && (!GetPawn() || MenuPawn.Get() != GetPawn()))
	{
		CloseMenu();
	}
	if (Boom && IsLocalController())
	{
		Boom->SocketOffset.Y = FMath::FInterpTo(Boom->SocketOffset.Y, double(ShoulderOffset), DeltaTime, 8.f);
	}
}

void ASurvival101PlayerController::ToggleCameraMenu()
{
	if (ActivePanel == EPanel::Camera)
	{
		CloseMenu();
		return;
	}

	ASurvival101Character* PlayerCharacter = Cast<ASurvival101Character>(GetPawn());
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!PlayerCharacter || !Viewport || !GetLocalPlayer())
	{
		return;
	}

	CloseMenu();
	MenuBoom = PlayerCharacter->GetCameraBoom();
	MenuWidget = SNew(SBox)
		.Visibility(EVisibility::SelfHitTestInvisible)
		.HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(32.f)
		[
			SNew(SBorder).Padding(20.f)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.015f, 0.025f, 0.04f, 0.96f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
					.Text_Lambda([Boom = MenuBoom]()
					{
						return FText::Format(NSLOCTEXT("Camera", "Distance", "Camera distance   {0} cm"),
							FText::AsNumber(Boom.IsValid() ? FMath::RoundToInt(Boom->TargetArmLength) : 0));
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 18)
				[
					SNew(SBox).WidthOverride(300)
					[
						SNew(SSlider).MinValue(ASurvival101Character::MinimumCameraDistance).MaxValue(650.f).IsFocusable(false)
						.SliderBarColor(FLinearColor(0.2f, 0.75f, 0.65f))
						.Value_Lambda([Boom = MenuBoom]() { return Boom.IsValid() ? Boom->TargetArmLength : ASurvival101Character::MinimumCameraDistance; })
						.OnValueChanged_Lambda([Boom = MenuBoom](float Distance)
						{
							if (Boom.IsValid())
							{
								Boom->TargetArmLength = Distance;
							}
						})
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
				[
					SNew(STextBlock).Text(NSLOCTEXT("Camera", "Side", "V   Swap shoulder"))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton).IsFocusable(false).HAlign(HAlign_Center)
					.Text(NSLOCTEXT("Camera", "Done", "Done   [C]"))
					.OnClicked(FOnClicked::CreateWeakLambda(this, [this]()
					{
						CloseMenu();
						return FReply::Handled();
					}))
				]
			]
		];

	ShowMenu(EPanel::Camera);
}

void ASurvival101PlayerController::ShowMenu(EPanel Panel)
{
	ActivePanel = Panel;
	ClearPickupPrompt();
	MenuPawn = GetPawn();
	GetWorld()->GetGameViewport()->AddViewportWidgetForPlayer(GetLocalPlayer(), MenuWidget.ToSharedRef(), 20);
	bPreviousCursor = bShowMouseCursor;
	bShowMouseCursor = true;
	SetIgnoreLookInput(true);
	SetIgnoreMoveInput(true);
	SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
}

void ASurvival101PlayerController::CloseMenu()
{
	if (!MenuWidget)
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->RemoveViewportWidgetForPlayer(GetLocalPlayer(), MenuWidget.ToSharedRef());
	}
	MenuWidget.Reset();
	MenuPawn.Reset();
	ActivePanel = EPanel::Closed;
	MenuBoom.Reset();
	SetIgnoreLookInput(false);
	SetIgnoreMoveInput(false);
	bShowMouseCursor = bPreviousCursor;
	SetInputMode(FInputModeGameOnly());
}

void ASurvival101PlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HotbarWidget && GetWorld()->GetGameViewport())
	{
		GetWorld()->GetGameViewport()->RemoveViewportWidgetForPlayer(GetLocalPlayer(), HotbarWidget.ToSharedRef());
		HotbarWidget.Reset();
	}
	ClearPickupPrompt();
	CloseMenu();
	if (CameraContext)
	{
		if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			Subsystem->RemoveMappingContext(CameraContext);
		}
	}
	Super::EndPlay(EndPlayReason);
}
