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
}

void ASurvival101PlayerController::BeginPlay()
{
	Super::BeginPlay();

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
					if (SwapShoulderAction)
					{
						CameraContext->MapKey(SwapShoulderAction, EKeys::V);
					}
				}
				Subsystem->AddMappingContext(CameraContext, 1);
				if (SwapShoulderAction)
				{
					Input->BindAction(SwapShoulderAction, ETriggerEvent::Started, this, &ThisClass::SwapShoulder);
				}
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
	ASurvival101Character* PlayerCharacter = Cast<ASurvival101Character>(GetPawn());
	USpringArmComponent* Boom = PlayerCharacter ? PlayerCharacter->GetCameraBoom() : nullptr;
	if (CameraMenu && (!Boom || MenuBoom.Get() != Boom))
	{
		CloseCameraMenu();
	}
	if (Boom && IsLocalController())
	{
		Boom->SocketOffset.Y = FMath::FInterpTo(Boom->SocketOffset.Y, double(ShoulderOffset), DeltaTime, 12.f);
	}
}

void ASurvival101PlayerController::ToggleCameraMenu()
{
	if (CameraMenu)
	{
		CloseCameraMenu();
		return;
	}

	ASurvival101Character* PlayerCharacter = Cast<ASurvival101Character>(GetPawn());
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!PlayerCharacter || !Viewport || !GetLocalPlayer())
	{
		return;
	}

	MenuBoom = PlayerCharacter->GetCameraBoom();
	CameraMenu = SNew(SBox)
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
						SNew(SSlider).MinValue(150.f).MaxValue(650.f).IsFocusable(false)
						.SliderBarColor(FLinearColor(0.2f, 0.75f, 0.65f))
						.Value_Lambda([Boom = MenuBoom]() { return Boom.IsValid() ? Boom->TargetArmLength : 400.f; })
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
						CloseCameraMenu();
						return FReply::Handled();
					}))
				]
			]
		];

	Viewport->AddViewportWidgetForPlayer(GetLocalPlayer(), CameraMenu.ToSharedRef(), 20);
	bPreviousCursor = bShowMouseCursor;
	bShowMouseCursor = true;
	SetIgnoreLookInput(true);
	SetIgnoreMoveInput(true);
	SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
}

void ASurvival101PlayerController::CloseCameraMenu()
{
	if (!CameraMenu)
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->RemoveViewportWidgetForPlayer(GetLocalPlayer(), CameraMenu.ToSharedRef());
	}
	CameraMenu.Reset();
	MenuBoom.Reset();
	SetIgnoreLookInput(false);
	SetIgnoreMoveInput(false);
	bShowMouseCursor = bPreviousCursor;
	SetInputMode(FInputModeGameOnly());
}

void ASurvival101PlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CloseCameraMenu();
	if (CameraContext)
	{
		if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			Subsystem->RemoveMappingContext(CameraContext);
		}
	}
	Super::EndPlay(EndPlayReason);
}
