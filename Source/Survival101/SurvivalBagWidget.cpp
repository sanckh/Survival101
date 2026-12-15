#include "Survival101PlayerController.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Input/DragAndDrop.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SCanvas.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SurvivalBag"

namespace
{
	const FLinearColor Mint(0.51f, 0.84f, 0.64f);
	const FLinearColor Muted(0.51f, 0.61f, 0.58f);
	const FLinearColor Tile(0.045f, 0.072f, 0.066f);
	const FLinearColor PanelColor(0.013f, 0.023f, 0.025f, 0.98f);
	const FSlateBrush* WhiteBrush() { return FCoreStyle::Get().GetBrush("WhiteBrush"); }

	class FBagDrag : public FDragDropOperation
	{
	public:
		DRAG_DROP_OPERATOR_TYPE(FBagDrag, FDragDropOperation)
		FName Item;
		TWeakObjectPtr<ASurvival101PlayerController> Controller;

		static TSharedRef<FBagDrag> Start(FName Id, ASurvival101PlayerController* PC)
		{
			const auto Op = MakeShared<FBagDrag>();
			Op->Item = Id;
			Op->Controller = PC;
			Op->Construct();
			return Op;
		}

		virtual TSharedPtr<SWidget> GetDefaultDecorator() const override
		{
			return SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Tile).Padding(10)
				[SNew(STextBlock).ColorAndOpacity(Mint).Text(FText::FromName(Item))];
		}
	};

	class SBagTile : public SBorder
	{
	public:
		SLATE_BEGIN_ARGS(SBagTile) {}
			SLATE_ARGUMENT(TWeakObjectPtr<ASurvival101PlayerController>, Controller)
			SLATE_ATTRIBUTE(FName, Item)
			SLATE_ARGUMENT(TFunction<void(FName, FVector2D)>, RightClick)
			SLATE_ARGUMENT(TFunction<void(FName)>, Accept)
			SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_END_ARGS()

		void Construct(const FArguments& Args)
		{
			PC = Args._Controller;
			Id = Args._Item;
			Right = Args._RightClick;
			Accept = Args._Accept;
			SBorder::Construct(SBorder::FArguments().Padding(8).BorderImage(WhiteBrush()).BorderBackgroundColor(Tile)[Args._Content.Widget]);
		}

		virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event) override
		{
			if (Id.Get().IsNone()) return FReply::Unhandled();
			if (Event.GetEffectingButton() == EKeys::RightMouseButton)
			{
				Right(Id.Get(), Event.GetScreenSpacePosition());
				return FReply::Handled();
			}
			if (Event.GetEffectingButton() == EKeys::LeftMouseButton)
				return FReply::Handled().DetectDrag(SharedThis(this), EKeys::LeftMouseButton);
			return FReply::Unhandled();
		}
		virtual FReply OnDragDetected(const FGeometry&, const FPointerEvent&) override
		{
			if (Id.Get().IsNone() || !PC.IsValid()) return FReply::Unhandled();
			return FReply::Handled().BeginDragDrop(FBagDrag::Start(Id.Get(), PC.Get()));
		}
		virtual FReply OnDrop(const FGeometry&, const FDragDropEvent& Event) override
		{
			auto Op = Event.GetOperationAs<FBagDrag>();
			if (!Op || !PC.IsValid() || Op->Controller != PC) return FReply::Unhandled();
			Accept(Op->Item);
			return FReply::Handled();
		}
	private:
		TWeakObjectPtr<ASurvival101PlayerController> PC;
		TAttribute<FName> Id;
		TFunction<void(FName, FVector2D)> Right;
		TFunction<void(FName)> Accept;
	};

	// Native outline icons keep the starter items usable without texture assets.
	class SBagIcon : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SBagIcon) {}
			SLATE_ATTRIBUTE(FName, Item)
			SLATE_ATTRIBUTE(UTexture2D*, Texture)
		SLATE_END_ARGS()
		void Construct(const FArguments& Args) { Id = Args._Item; Texture = Args._Texture; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(32,32); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out,
			int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			const FName Name = Id.Get();
			if (Name.IsNone()) return Layer;
			if (UTexture2D* Asset = Texture.Get())
			{
				Brush.SetResourceObject(Asset);
				Brush.DrawAs = ESlateBrushDrawType::Image;
				FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(), &Brush, ESlateDrawEffect::None, Style.GetColorAndOpacityTint());
				return Layer;
			}
			auto Line = [&](TArray<FVector2f> Points)
			{
				FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Mint * Style.GetColorAndOpacityTint(), true, 1.7f);
			};
			if (Name == TEXT("Wood"))
			{
				Line({{3,19},{19,4},{25,5},{29,10},{28,15},{13,28},{7,28},{3,24},{3,19},{9,18},{13,22},{13,28}});
				Line({{13,16},{22,8}});
			}
			else if (Name == TEXT("Stone"))
			{
				Line({{2,20},{9,8},{21,5},{30,18},{24,26},{9,26},{2,20},{16,17},{21,5}});
				Line({{16,17},{24,26}});
			}
			else if (Name == TEXT("Fiber"))
			{
				Line({{4,29},{23,9}});
				Line({{8,24},{8,15},{14,8},{28,4},{25,16},{17,23},{8,24}});
			}
			else if (Name == TEXT("Hat"))
			{
				Line({{3,21},{8,17},{11,7},{21,7},{24,17},{29,21},{26,24},{6,24},{3,21}});
				Line({{8,17},{24,17}});
			}
			else if (Name == TEXT("Vest"))
				Line({{5,27},{5,14},{8,11},{8,4},{12,4},{16,10},{20,4},{24,4},{24,11},{27,14},{27,27},{5,27}});
			else if (Name == TEXT("Boots"))
				Line({{5,4},{17,4},{17,15},{27,20},{28,26},{5,26},{5,4},{5,10},{17,10}});
			else
				Line({{4,9},{16,3},{28,9},{28,23},{16,29},{4,23},{4,9},{16,15},{28,9},{16,15},{16,29}});
			return Layer;
		}
	private:
		TAttribute<FName> Id;
		TAttribute<UTexture2D*> Texture;
		mutable FSlateBrush Brush;
	};
}

class SSurvivalBag : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSurvivalBag) {}
		SLATE_ARGUMENT(ASurvival101PlayerController*, Controller)
		SLATE_ARGUMENT(bool, Compact)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		PC = Args._Controller;
		if (Args._Compact)
		{
			const auto Bar = SNew(SHorizontalBox);
			for (int32 I = 0; I < 5; ++I)
			{
				Bar->AddSlot().FillWidth(1).Padding(2)
				[
					SNew(SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
					.ColorAndOpacity_Lambda([Owner = PC, I]()
					{
						const bool bAssigned = Owner.IsValid() && Owner->Hotbar.IsValidIndex(I) && !Owner->Hotbar[I].IsNone();
						return FLinearColor(1, 1, 1, bAssigned ? 0.75f : 0.5f);
					})
					[MakeTile(ERow::Shortcut, I)]
				];
			}

			ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,0,0,ASurvival101PlayerController::HotbarBottom)
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
				[SNew(SBox).WidthOverride(520).HeightOverride(ASurvival101PlayerController::HotbarHeight)[Bar]]
			];
			return;
		}

		const auto Gear = SNew(SVerticalBox);
		for (int32 I = 0; I < 4; ++I)
			Gear->AddSlot().FillHeight(1).Padding(2)[MakeTile(ERow::Gear, I)];

		// Let the separate HUD bar receive drops below the bag, while keeping popups above it.
		SetVisibility(EVisibility::SelfHitTestInvisible);
		ChildSlot
		[
			SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
			+ SOverlay::Slot().Padding(0,0,0,ASurvival101PlayerController::AboveHotbar)[MakePanel(Gear)]
			// Catch outside clicks even over the separate hotbar, without activating the control beneath.
			+ SOverlay::Slot()
			[
				SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
				.Visibility_Lambda([Pick = Selection, Owner = PC]()
				{
					return Pick->IsOpen(Owner) ? EVisibility::Visible : EVisibility::Collapsed;
				})
				.OnMouseButtonDown_Lambda([Pick = Selection](const FGeometry&, const FPointerEvent& Event)
				{
					Pick->Close();
					return FReply::Handled();
				})
			]
			+ SOverlay::Slot()
			[
				SNew(SCanvas).Visibility(EVisibility::SelfHitTestInvisible)
				+ SCanvas::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
				.Position_Lambda([Pick = Selection]() { return Pick->bDrop ? Pick->DropPosition : Pick->Position; })
				.Size_Lambda([Pick = Selection]() { return Pick->bDrop ? Pick->DropSize : Pick->Size; })
				[
					SNew(SWidgetSwitcher).WidgetIndex_Lambda([Pick = Selection]() { return Pick->bDrop ? 1 : 0; })
					.Visibility_Lambda([Pick = Selection, Owner = PC]()
					{
						return Pick->IsOpen(Owner) ? EVisibility::Visible : EVisibility::Collapsed;
					})
					+ SWidgetSwitcher::Slot()[MakeActions()]
					+ SWidgetSwitcher::Slot()[MakeDropControls()]
				]
				+ SCanvas::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
				.Position_Lambda([Pick = Selection]() { return Pick->SlotPosition; })
				.Size_Lambda([Pick = Selection]() { return Pick->SlotSize; })
				[
					SNew(SBox).Visibility_Lambda([Pick = Selection, Owner = PC]()
					{
						return Pick->bSlots && !Pick->bDrop && Pick->IsOpen(Owner) ? EVisibility::Visible : EVisibility::Collapsed;
					})
					[MakeSlots()]
				]
			]
		];
	}

private:
	enum class ERow { Bag, Gear, Shortcut };
	enum class EPage { Inventory, Equipment };
	TWeakObjectPtr<ASurvival101PlayerController> PC;
	struct FSelection
	{
		FName Item;
		int32 Amount = 1;
		EPage Page = EPage::Inventory;
		FVector2D Position = FVector2D::ZeroVector;
		FVector2D Size = FVector2D::ZeroVector;
		FVector2D DropPosition = FVector2D::ZeroVector;
		FVector2D DropSize = FVector2D::ZeroVector;
		FVector2D SlotPosition = FVector2D::ZeroVector;
		FVector2D SlotSize = FVector2D::ZeroVector;
		bool bDrop = false;
		bool bSlots = false;
		bool bSlotsLeft = false;

		bool IsOpen(TWeakObjectPtr<ASurvival101PlayerController> Owner) const
		{
			return !Item.IsNone() && Owner.IsValid() && Owner->CountItem(Item) > 0;
		}

		void Close()
		{
			Item = NAME_None;
			bSlots = bDrop = false;
		}
	};
	TSharedRef<FSelection> Selection = MakeShared<FSelection>();

	void OpenItemMenu(FName Item, FVector2D Cursor)
	{
		const FGeometry& Geometry = GetCachedGeometry();
		const FVector2D Local = Geometry.AbsoluteToLocal(Cursor);
		const FVector2D Bounds = Geometry.GetLocalSize();
		Selection->Close();
		const double Width = FMath::Min(1.0, Bounds.X / 280.0);
		Selection->Size = FVector2D(176 * Width, FMath::Min(120.0, Bounds.Y));
		Selection->SlotSize = FVector2D(104 * Width, FMath::Min(196.0, Bounds.Y));
		Selection->DropSize = FVector2D(FMath::Min(256.0, Bounds.X), FMath::Min(142.0, Bounds.Y));
		const auto Place = [Local, Bounds](FVector2D Size)
		{
			const FVector2D Limit = Bounds - Size;
			return FVector2D(FMath::Clamp(Local.X, 0.0, Limit.X),
				FMath::Clamp(Local.Y <= Limit.Y ? Local.Y : Local.Y - Size.Y, 0.0, Limit.Y));
		};
		Selection->DropPosition = Place(Selection->DropSize);
		Selection->Position = Place(Selection->Size);
		Selection->bSlotsLeft = Selection->Position.X + Selection->Size.X + Selection->SlotSize.X > Bounds.X;
		if (Selection->bSlotsLeft)
			Selection->Position.X = FMath::Max(Selection->Position.X, Selection->SlotSize.X);
		Selection->SlotPosition = FVector2D(Selection->Position.X +
			(Selection->bSlotsLeft ? -Selection->SlotSize.X : Selection->Size.X),
			FMath::Min(Selection->Position.Y, Bounds.Y - Selection->SlotSize.Y));
		Selection->Amount = 1;
		Selection->Item = Item;
	}

	TSharedRef<SWidget> MakeTab(EPage Page, FText Label)
	{
		return SNew(SButton).IsFocusable(false).ContentPadding(FMargin(14,8))
			.ButtonColorAndOpacity_Lambda([Pick = Selection, Page]() -> FSlateColor
			{
				return Pick->Page == Page ? FLinearColor(0.14f,0.35f,0.27f) : Tile;
			})
			.OnClicked_Lambda([Pick = Selection, Page, Owner = PC]()
			{
				Pick->Page = Page;
				Pick->Close();
				if (Owner.IsValid()) Owner->BagMessage = FText::GetEmpty();
				return FReply::Handled();
			})
			[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",13)).Text(Label).ColorAndOpacity(FLinearColor::White)];
	}

	TSharedRef<SWidget> MakeItems()
	{
		const auto Items = SNew(SScrollBox);
		Items->AddSlot()
		[
			SNew(STextBlock).ColorAndOpacity(Muted).Justification(ETextJustify::Center)
			.Margin(FMargin(0,32)).Text(LOCTEXT("Empty", "Your bag is empty"))
			.Visibility_Lambda([Owner = PC]() { return Owner.IsValid() && Owner->Inventory.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed; })
		];
		for (int32 I = 0; I < ASurvival101PlayerController::InventoryCapacity; ++I)
		{
			Items->AddSlot()
			[
				SNew(SBox).Padding(2)
				.Visibility_Lambda([Owner = PC,I]() { return Owner.IsValid() && Owner->Inventory.IsValidIndex(I) ? EVisibility::Visible : EVisibility::Collapsed; })
				[MakeTile(ERow::Bag, I)]
			];
		}

		return Items;
	}

	TSharedRef<SWidget> MakePanel(TSharedRef<SWidget> Gear)
	{
		return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			.HAlign(HAlign_Right).VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(596).Padding(18)
				[
					SNew(SBorder).Padding(18).BorderImage(WhiteBrush()).BorderBackgroundColor(PanelColor)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(2,0,2,10)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth()[MakeTab(EPage::Inventory, LOCTEXT("Bag","Inventory"))]
							+ SHorizontalBox::Slot().AutoWidth().Padding(4,0)[MakeTab(EPage::Equipment, LOCTEXT("GearTab","Equipment"))]
							+ SHorizontalBox::Slot().FillWidth(1)[SNullWidget::NullWidget]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock).ColorAndOpacity(Mint)
								.Text_Lambda([Owner = PC]()
								{
									if (!Owner.IsValid()) return FText::GetEmpty();
									return FText::Format(LOCTEXT("Space","Bag Space  {0} / {1}"), Owner->UsedBagSpace(), Owner->InventoryCapacity);
								})
							]
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SBox).HeightOverride(264)
							[
								SNew(SWidgetSwitcher).WidgetIndex_Lambda([Pick = Selection]() { return static_cast<int32>(Pick->Page); })
								+ SWidgetSwitcher::Slot()[MakeItems()]
								+ SWidgetSwitcher::Slot()
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().FillWidth(0.38f).Padding(0,0,8,0)[Gear]
									+ SHorizontalBox::Slot().FillWidth(0.62f)[MakeItems()]
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(2,8)
						[
							SNew(STextBlock).ColorAndOpacity(Muted)
							.Text_Lambda([Pick = Selection, Owner = PC]()
							{
								if (Owner.IsValid() && !Owner->BagMessage.IsEmpty()) return Owner->BagMessage;
								return Pick->Page == EPage::Inventory
									? LOCTEXT("ItemHelp","Right-click to assign a slot or drop. Drag to reorder.")
									: LOCTEXT("GearHelp","Drag an item onto a slot. Right-click a slot to unequip.");
							})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(2,12,2,0)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
							[SNew(STextBlock).ColorAndOpacity(Muted).Text(LOCTEXT("ClearHotbar","Right-click a hotbar slot to clear it."))]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SButton).IsFocusable(false).ContentPadding(FMargin(14,5)).Text(LOCTEXT("Close","Close   [I]"))
								.OnClicked_Lambda([Owner = PC]() { if (Owner.IsValid()) Owner->CloseMenu(); return FReply::Handled(); })
							]
						]
					]
				]
			];
	}

	TSharedRef<SWidget> MakeActions()
	{
		const auto List = SNew(SVerticalBox);
		List->AddSlot().FillHeight(1)
		[
			SNew(SButton).IsFocusable(false).ButtonColorAndOpacity(Tile).ContentPadding(FMargin(10, 2))
			.OnHovered_Lambda([Pick = Selection]() { Pick->bSlots = true; })
			.OnClicked_Lambda([Pick = Selection]() { Pick->bSlots = true; return FReply::Handled(); })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[SNew(STextBlock).ColorAndOpacity(FLinearColor::White).Text(LOCTEXT("EquipSlot", "Equip Slot"))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[SNew(STextBlock).ColorAndOpacity(Mint).Text_Lambda([Pick = Selection]()
				{
					return FText::FromString(Pick->bSlotsLeft ? TEXT("<") : TEXT(">"));
				})]
			]
		];
		List->AddSlot().FillHeight(1)
		[
			SNew(SButton).IsFocusable(false).ButtonColorAndOpacity(Tile).ContentPadding(FMargin(10, 2))
			.OnHovered_Lambda([Pick = Selection]() { Pick->bSlots = false; })
			.OnClicked_Lambda([Pick = Selection]()
			{
				Pick->bSlots = false;
				Pick->bDrop = true;
				return FReply::Handled();
			})
			[SNew(STextBlock).ColorAndOpacity(FLinearColor::White).Text(LOCTEXT("DropAction", "Drop"))]
		];
		List->AddSlot().FillHeight(1)
		[
			SNew(SButton).IsFocusable(false).ButtonColorAndOpacity(Tile).ContentPadding(FMargin(10, 2))
			.OnHovered_Lambda([Pick = Selection]() { Pick->bSlots = false; })
			.OnClicked_Lambda([Pick = Selection]() { Pick->Close(); return FReply::Handled(); })
			[SNew(STextBlock).ColorAndOpacity(Muted).Text(LOCTEXT("Cancel","Cancel"))]
		];
		return SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(PanelColor).Padding(3)[List];
	}

	TSharedRef<SWidget> MakeSlots()
	{
		const auto List = SNew(SVerticalBox);
		for (int32 Index = 0; Index < 5; ++Index)
		{
			List->AddSlot().FillHeight(1)
			[
				SNew(SButton).IsFocusable(false).ButtonColorAndOpacity(Tile).ContentPadding(FMargin(10,2))
				.OnClicked_Lambda([Owner = PC, Pick = Selection, Index]()
				{
					if (Pick->IsOpen(Owner))
						Owner->ServerAssignItem(Pick->Item, false, Index);
					Pick->Close();
					return FReply::Handled();
				})
				[SNew(STextBlock).ColorAndOpacity(FLinearColor::White)
					.Text(FText::Format(LOCTEXT("HotbarSlot","Slot {0}"), Index + 1))]
			];
		}
		return SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(PanelColor).Padding(3)[List];
	}

	TSharedRef<SWidget> MakeDropControls()
	{
		auto Maximum = [Owner = PC, Pick = Selection]() { return Owner.IsValid() ? Owner->CountItem(Pick->Item) : 0; };
		return SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Mint).Padding(1)
		[
			SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(PanelColor).Padding(12)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",12))
					.Clipping(EWidgetClipping::ClipToBounds).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					.Text_Lambda([Pick = Selection]() { return FText::Format(LOCTEXT("DropTitle","Drop {0}"), FText::FromName(Pick->Item)); })
				]
				+ SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1)
					[
						SNew(SSpinBox<int32>).MinDesiredWidth(70).MinValue(1).Delta(1)
						.MaxValue_Lambda([Maximum]() -> TOptional<int32> { return FMath::Max(1, Maximum()); })
						.Value_Lambda([Pick = Selection, Maximum]() { return FMath::Min(Pick->Amount, FMath::Max(1, Maximum())); })
						.OnValueChanged_Lambda([Pick = Selection](int32 N) { Pick->Amount = N; })
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(6,0)
					[
						SNew(STextBlock).ColorAndOpacity(Muted)
						.Text_Lambda([Maximum]() { return FText::Format(LOCTEXT("OutOf","of {0}"), Maximum()); })
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[SNew(SButton).IsFocusable(false).Text(LOCTEXT("All","All")).OnClicked_Lambda([Pick = Selection, Maximum]() { Pick->Amount = Maximum(); return FReply::Handled(); })]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)
					[
						SNew(SButton).HAlign(HAlign_Center).ContentPadding(FMargin(8,5)).IsFocusable(false).Text(LOCTEXT("Cancel","Cancel"))
						.OnClicked_Lambda([Pick = Selection]() { Pick->Close(); return FReply::Handled(); })
					]
					+ SHorizontalBox::Slot().FillWidth(1)
					[
						SNew(SButton).HAlign(HAlign_Center).ContentPadding(FMargin(8,5)).IsFocusable(false).Text(LOCTEXT("Drop","Drop"))
						.OnClicked_Lambda([Owner = PC, Pick = Selection, Maximum]()
						{
							if (Owner.IsValid() && Maximum() > 0)
								Owner->ServerDropItem(Pick->Item, FMath::Clamp(Pick->Amount, 1, Maximum()));
							Pick->Close();
							return FReply::Handled();
						})
					]
				]
			]
		];
	}

	TSharedRef<SWidget> MakeTile(ERow Row, int32 Index)
	{
		auto Id = [Owner = PC, Row, Index]() -> FName
		{
			if (!Owner.IsValid()) return NAME_None;
			if (Row == ERow::Bag)
				return Owner->Inventory.IsValidIndex(Index) ? Owner->Inventory[Index].ItemId : NAME_None;
			const auto& Slots = Row == ERow::Gear ? Owner->Equipment : Owner->Hotbar;
			return Slots.IsValidIndex(Index) ? Slots[Index] : NAME_None;
		};
		auto Description = [Owner = PC, Id]()
		{
			if (!Owner.IsValid() || Id().IsNone()) return FText::GetEmpty();
			const auto* Info = Owner->ItemDetails.Find(Id());
			return Info && !Info->Description.IsEmpty() ? Info->Description : FText::FromName(Id());
		};
		auto Label = [Row, Index, Id]()
		{
			static const TCHAR* Names[] = {TEXT("Hand"), TEXT("Head"), TEXT("Body"), TEXT("Feet")};
			if (Row == ERow::Gear) return FText::FromString(Names[Index]);
			if (Row == ERow::Shortcut) return FText::AsNumber(Index+1);
			return FText::FromName(Id());
		};
		auto Name = [Id]() { return Id().IsNone() ? LOCTEXT("Blank","-") : FText::FromName(Id()); };
		auto IsEquipped = [Owner = PC, Id]()
		{
			const FName Item = Id();
			return Owner.IsValid() && !Item.IsNone() && Owner->Equipment.Contains(Item);
		};
		const auto Cell = SNew(SBagTile).Controller(PC).Item_Lambda(Id).ToolTipText_Lambda(Description)
			.RightClick([Owner = PC, Row, Index, WeakBag = SharedThis(this).ToWeakPtr()](FName Item, FVector2D Cursor)
			{
				if (!Owner.IsValid()) return;
				Owner->BagMessage = FText::GetEmpty();
				if (Row == ERow::Bag)
				{
					if (const auto Bag = WeakBag.Pin()) Bag->OpenItemMenu(Item, Cursor);
				}
				else Owner->ServerAssignItem(NAME_None, Row == ERow::Gear, Index);
			})
			.Accept([Owner = PC, Row, Id, Index](FName Item)
			{
				if (!Owner.IsValid()) return;
				Owner->BagMessage = FText::GetEmpty();
				if (Row == ERow::Bag) Owner->ServerSwapItems(Item, Id());
				else if (Row == ERow::Gear && static_cast<int32>(Owner->SlotFor(Item)) != Index)
					Owner->BagMessage = LOCTEXT("Wrong","That item does not fit this equipment slot.");
				else Owner->ServerAssignItem(Item, Row == ERow::Gear, Index);
			})
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0)
				[
					SNew(SBagIcon).Item_Lambda(Id).Texture_Lambda([Owner = PC, Id]() -> UTexture2D*
					{
						const auto* Info = Owner.IsValid() ? Owner->ItemDetails.Find(Id()) : nullptr;
						return Info ? Info->Icon.Get() : nullptr;
					})
				]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",10)).Text_Lambda(Label)
						.Clipping(EWidgetClipping::ClipToBounds).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
						.ColorAndOpacity_Lambda([IsEquipped]() -> FSlateColor
						{
							return IsEquipped() ? Mint : FLinearColor::White;
						})
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular",9)).ColorAndOpacity(Muted)
						.Clipping(EWidgetClipping::ClipToBounds).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
						.Text_Lambda([Row, Description, Name]() { return Row == ERow::Bag ? Description() : Name(); })
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor(0.06f,0.2f,0.14f))
					.Padding(FMargin(7,3))
					.Visibility_Lambda([IsEquipped, Row]()
					{
						return Row == ERow::Bag && IsEquipped() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
					})
					[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",9)).ColorAndOpacity(Mint).Text(LOCTEXT("Worn","Equipped"))]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Row == ERow::Bag ? 10.f : 0.f,0,0,0)
				[
					SNew(STextBlock).ColorAndOpacity(Mint).Text_Lambda([Owner = PC, Id, Row]()
					{
						return Owner.IsValid() && Row == ERow::Bag ? FText::AsNumber(Owner->CountItem(Id())) : FText::GetEmpty();
					})
				]
			];
		return Cell;
	}
};

void ASurvival101PlayerController::ToggleInventory()
{
	if (ActivePanel == EPanel::Inventory) { CloseMenu(); return; }
	if (!GetPawn() || !GetLocalPlayer() || !GetWorld()->GetGameViewport()) return;
	CloseMenu();
	BagMessage = FText::GetEmpty();
	MenuWidget = SNew(SSurvivalBag).Controller(this).Compact(false);
	ShowMenu(EPanel::Inventory);
}

void ASurvival101PlayerController::UpdateHotbar()
{
	if (!GetLocalPlayer() || !GetWorld()->GetGameViewport()) return;
	const bool bShow = GetPawn() != nullptr;
	if (bShow && !HotbarWidget)
	{
		HotbarWidget = SNew(SSurvivalBag).Controller(this).Compact(true);
		GetWorld()->GetGameViewport()->AddViewportWidgetForPlayer(GetLocalPlayer(), HotbarWidget.ToSharedRef(), 5);
	}
	else if (!bShow && HotbarWidget)
	{
		GetWorld()->GetGameViewport()->RemoveViewportWidgetForPlayer(GetLocalPlayer(), HotbarWidget.ToSharedRef());
		HotbarWidget.Reset();
	}
	if (HotbarWidget)
	{
		HotbarWidget->SetVisibility(ActivePanel == EPanel::Inventory
			? EVisibility::SelfHitTestInvisible : EVisibility::HitTestInvisible);
	}
}
#undef LOCTEXT_NAMESPACE
