#include "UI/AyCraftScreen.h"
#include "Build/AyWorkbench.h"
#include "Inventory/AyInventoryComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "AyCraft"

namespace AyCraftScreenStyle
{
	const FLinearColor CsIvory(0.949f, 0.937f, 0.914f, 1.f);
	const FLinearColor CsTurquoise(0.247f, 0.663f, 0.647f, 1.f);
	const FLinearColor CsGold(0.807f, 0.539f, 0.195f, 1.f);
	const FLinearColor CsSmoke(0.055f, 0.078f, 0.094f, 0.72f);
	const FLinearColor CsRed(0.75f, 0.22f, 0.16f, 1.f);
	constexpr int32 CsColumns = 10;
	constexpr float CsSlotPx = 72.f;

	FSlateBrush CsRounded(const FLinearColor& Fill, const FLinearColor& Outline, float Width, float Radius = 6.f)
	{
		FSlateBrush B;
		B.DrawAs = ESlateBrushDrawType::RoundedBox;
		B.TintColor = FSlateColor(Fill);
		B.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius), FSlateColor(Outline), Width);
		B.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		return B;
	}
}
using namespace AyCraftScreenStyle;

void UAyCraftClick::Clicked()
{
	if (UAyCraftScreen* S = Screen.Get())
	{
		S->OnClick(Kind, Index);
	}
}

void UAyCraftScreen::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	Font = LoadObject<UFont>(nullptr, TEXT("/Game/UI/Fonts/F_InterRegular.F_InterRegular"));
}

void UAyCraftScreen::Setup(UAyInventoryComponent* InInventory, AAyWorkbench* InWorkbench)
{
	Inventory = InInventory;
	Workbench = InWorkbench;
	Build();
	RefreshSlots();
	RefreshRecipes();
	if (SlotButtons.Num() > 0)
	{
		SlotButtons[0]->SetKeyboardFocus();
	}
}

UTextBlock* UAyCraftScreen::MakeText(const FText& Text, float Size, const FLinearColor& Color)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(Text);
	if (Font)
	{
		T->SetFont(FSlateFontInfo(Font, FMath::RoundToInt(Size)));
	}
	T->SetColorAndOpacity(FSlateColor(Color));
	return T;
}

UButton* UAyCraftScreen::MakeButton(UWidget* Content, int32 Kind, int32 Index)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Style = B->GetStyle();
	Style.Normal = CsRounded(FLinearColor(1.f, 1.f, 1.f, 0.04f), FLinearColor(1.f, 1.f, 1.f, 0.10f), 1.f);
	Style.Hovered = CsRounded(FLinearColor(1.f, 1.f, 1.f, 0.10f), CsTurquoise.CopyWithNewOpacity(0.8f), 1.5f);
	Style.Pressed = CsRounded(CsTurquoise.CopyWithNewOpacity(0.25f), CsTurquoise, 2.f);
	Style.Disabled = CsRounded(FLinearColor(0.f, 0.f, 0.f, 0.1f), FLinearColor(1.f, 1.f, 1.f, 0.05f), 1.f);
	Style.NormalPadding = FMargin(6.f);
	Style.PressedPadding = FMargin(6.f);
	B->SetStyle(Style);
	if (Content)
	{
		B->AddChild(Content);
	}
	UAyCraftClick* C = NewObject<UAyCraftClick>(this);
	C->Screen = this;
	C->Kind = Kind;
	C->Index = Index;
	Clicks.Add(C);
	B->OnClicked.AddDynamic(C, &UAyCraftClick::Clicked);
	return B;
}

UTexture2D* UAyCraftScreen::IconOf(FName Item) const
{
	const FAyItemDef* D = Inventory.IsValid() ? Inventory->FindDef(Item) : nullptr;
	return D ? D->Icon.LoadSynchronous() : nullptr;
}

FText UAyCraftScreen::NameOf(FName Item) const
{
	const FAyItemDef* D = Inventory.IsValid() ? Inventory->FindDef(Item) : nullptr;
	return D ? D->DisplayName : FText::FromName(Item);
}

void UAyCraftScreen::Build()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	UBackgroundBlur* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
	Blur->SetBlurStrength(6.f);
	UBorder* Shade = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Shade->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.35f));
	Blur->AddChild(Shade);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Blur))
	{
		S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		S->SetOffsets(FMargin(0.f));
	}

	UHorizontalBox* Columns2 = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Columns2))
	{
		S->SetAnchors(FAnchors(0.5f, 0.5f));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetAutoSize(true);
	}

	UBorder* BagPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	BagPanel->SetBrush(CsRounded(CsSmoke, FLinearColor(1.f, 1.f, 1.f, 0.12f), 1.f, 10.f));
	BagPanel->SetPadding(FMargin(24.f));
	Columns2->AddChildToHorizontalBox(BagPanel)->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f));
	UVerticalBox* Bag = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	BagPanel->SetContent(Bag);
	Bag->AddChildToVerticalBox(MakeText(LOCTEXT("Bag", "SAC"), 26.f, CsIvory))->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	Bag->AddChildToVerticalBox(MakeText(LOCTEXT("BagHelp", "Choisir une case puis une autre pour déplacer. La première rangée est la barre d'outils."), 14.f, CsIvory.CopyWithNewOpacity(0.6f)))->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass());
	Grid->SetSlotPadding(FMargin(3.f));
	Bag->AddChildToVerticalBox(Grid);
	const int32 N = Inventory.IsValid() ? Inventory->SlotCount : 40;
	SlotButtons.Reset(); SlotFrames.Reset(); SlotIcons.Reset(); SlotCounts.Reset(); SlotNames.Reset();
	for (int32 i = 0; i < N; ++i)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(CsSlotPx);
		Box->SetHeightOverride(CsSlotPx);
		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Frame->SetPadding(FMargin(0.f));
		UOverlay* Ov = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Icon->SetDesiredSizeOverride(FVector2D(CsSlotPx - 10.f, CsSlotPx - 10.f));
		UTextBlock* Name = MakeText(FText::GetEmpty(), 11.f, CsIvory.CopyWithNewOpacity(0.85f));
		Name->SetAutoWrapText(true);
		Name->SetJustification(ETextJustify::Center);
		UTextBlock* Count = MakeText(FText::GetEmpty(), 14.f, CsIvory);
		if (UOverlaySlot* OS = Ov->AddChildToOverlay(Name)) { OS->SetHorizontalAlignment(HAlign_Center); OS->SetVerticalAlignment(VAlign_Center); }
		if (UOverlaySlot* OS = Ov->AddChildToOverlay(Icon)) { OS->SetHorizontalAlignment(HAlign_Fill); OS->SetVerticalAlignment(VAlign_Fill); OS->SetPadding(FMargin(2.f)); }
		if (UOverlaySlot* OS = Ov->AddChildToOverlay(Count)) { OS->SetHorizontalAlignment(HAlign_Right); OS->SetVerticalAlignment(VAlign_Bottom); }
		Frame->SetContent(Ov);
		UButton* B = MakeButton(Frame, 0, i);
		Box->SetContent(B);
		if (UUniformGridSlot* GS = Grid->AddChildToUniformGrid(Box, i / CsColumns, i % CsColumns))
		{
			GS->SetHorizontalAlignment(HAlign_Fill);
		}
		if (i == CsColumns - 1)
		{
		}
		SlotButtons.Add(B); SlotFrames.Add(Frame); SlotIcons.Add(Icon); SlotCounts.Add(Count); SlotNames.Add(Name);
	}
	ItemNameText = MakeText(FText::GetEmpty(), 18.f, CsIvory);
	Bag->AddChildToVerticalBox(ItemNameText)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	Bag->AddChildToVerticalBox(MakeText(LOCTEXT("Keys", "Clic / gâchette : utiliser · 1-0, molette : outil · R tourner · T incliner une pièce · E porte, établi · Tab fermer"),
		13.f, CsIvory.CopyWithNewOpacity(0.5f)))->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));

	if (!Workbench.IsValid())
	{
		return;
	}
	UBorder* RPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	RPanel->SetBrush(CsRounded(CsSmoke, FLinearColor(1.f, 1.f, 1.f, 0.12f), 1.f, 10.f));
	RPanel->SetPadding(FMargin(24.f));
	USizeBox* RSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	RSize->SetWidthOverride(620.f);
	RSize->SetHeightOverride(600.f);
	RSize->SetContent(RPanel);
	Columns2->AddChildToHorizontalBox(RSize);
	RecipePanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	RPanel->SetContent(RecipePanel);
	RecipePanel->AddChildToVerticalBox(MakeText(LOCTEXT("Bench", "ÉTABLI"), 26.f, CsIvory))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	UHorizontalBox* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	RecipePanel->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	TabButtons.Reset();
	const FText TabNames[] = { LOCTEXT("CatTools", "Outils"), LOCTEXT("CatMaterials", "Matériaux"), LOCTEXT("CatBuild", "Construction") };
	for (int32 t = 0; t < 3; ++t)
	{
		UButton* B = MakeButton(MakeText(TabNames[t], 17.f, CsIvory), 2, t);
		Tabs->AddChildToHorizontalBox(B)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		TabButtons.Add(B);
	}
	UHorizontalBox* Body = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	RecipePanel->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	USizeBox* ListSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ListSize->SetWidthOverride(250.f);
	RecipeList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	ListSize->SetContent(RecipeList);
	Body->AddChildToHorizontalBox(ListSize)->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));
	UVerticalBox* Detail = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Body->AddChildToHorizontalBox(Detail)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	DetailTitle = MakeText(FText::GetEmpty(), 22.f, CsGold);
	Detail->AddChildToVerticalBox(DetailTitle);
	DetailDesc = MakeText(FText::GetEmpty(), 14.f, CsIvory.CopyWithNewOpacity(0.75f));
	DetailDesc->SetAutoWrapText(true);
	Detail->AddChildToVerticalBox(DetailDesc)->SetPadding(FMargin(0.f, 6.f, 0.f, 12.f));
	DetailIngredients = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Detail->AddChildToVerticalBox(DetailIngredients)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UHorizontalBox* Btns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Detail->AddChildToVerticalBox(Btns)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	CraftButton = MakeButton(MakeText(LOCTEXT("Craft", "Fabriquer"), 18.f, CsIvory), 3, 0);
	Craft5Button = MakeButton(MakeText(LOCTEXT("Craft5", "× 5"), 18.f, CsIvory), 4, 0);
	Btns->AddChildToHorizontalBox(CraftButton)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	Btns->AddChildToHorizontalBox(Craft5Button);
	StatusText = MakeText(FText::GetEmpty(), 15.f, CsTurquoise);
	Detail->AddChildToVerticalBox(StatusText)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
}

void UAyCraftScreen::RefreshSlots()
{
	const UAyInventoryComponent* Inv = Inventory.Get();
	if (!Inv)
	{
		return;
	}
	const TArray<FAyItemStack>& Slots = Inv->GetSlots();
	for (int32 i = 0; i < SlotButtons.Num(); ++i)
	{
		const FAyItemStack S = Slots.IsValidIndex(i) ? Slots[i] : FAyItemStack();
		UTexture2D* Tex = S.IsEmpty() ? nullptr : IconOf(S.ItemId);
		SlotIcons[i]->SetVisibility(Tex ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Tex) { SlotIcons[i]->SetBrushFromTexture(Tex, false); }
		SlotNames[i]->SetText(!S.IsEmpty() && !Tex ? NameOf(S.ItemId) : FText::GetEmpty());
		SlotCounts[i]->SetText(S.Count > 1 ? FText::AsNumber(S.Count) : FText::GetEmpty());
		const bool bHot = i < Inv->HotbarSize;
		const bool bActive = i == Inv->GetActiveSlot();
		const bool bSel = i == SelectedSlot;
		const FLinearColor Outline = bSel ? CsTurquoise : bActive ? CsGold : bHot ? CsGold.CopyWithNewOpacity(0.35f) : FLinearColor(1.f, 1.f, 1.f, 0.f);
		SlotFrames[i]->SetBrush(CsRounded(bSel ? CsTurquoise.CopyWithNewOpacity(0.18f) : FLinearColor(0.f, 0.f, 0.f, 0.f), Outline, bSel || bActive ? 2.f : 1.f, 5.f));
	}
	LastSeenChange = Inv->GetLastChangeTime();
}

void UAyCraftScreen::RefreshRecipes()
{
	AAyWorkbench* WB = Workbench.Get();
	if (!WB || !RecipeList)
	{
		return;
	}
	const TArray<FAyRecipe>& Recipes = WB->GetRecipes();
	const FText TabNames[] = { LOCTEXT("CatTools", "Outils"), LOCTEXT("CatMaterials", "Matériaux"), LOCTEXT("CatBuild", "Construction") };
	RecipeList->ClearChildren();
	RecipeButtons.Reset();
	VisibleRecipes.Reset();
	for (int32 r = 0; r < Recipes.Num(); ++r)
	{
		if (!Recipes[r].Category.EqualTo(TabNames[Tab]))
		{
			continue;
		}
		const int32 Can = Inventory.IsValid() ? AyCraft::MaxCrafts(*Inventory, Recipes[r]) : 0;
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		if (UTexture2D* T = IconOf(Recipes[r].Output)) { Icon->SetBrushFromTexture(T, false); }
		Icon->SetDesiredSizeOverride(FVector2D(36.f, 36.f));
		Row->AddChildToHorizontalBox(Icon)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		const FText Label = Recipes[r].OutputCount > 1 ? FText::Format(LOCTEXT("RowN", "{0} ×{1}"), NameOf(Recipes[r].Output), Recipes[r].OutputCount) : NameOf(Recipes[r].Output);
		UTextBlock* T = MakeText(Label, 16.f, Can > 0 ? CsIvory : CsIvory.CopyWithNewOpacity(0.45f));
		Row->AddChildToHorizontalBox(T)->SetVerticalAlignment(VAlign_Center);
		UButton* B = MakeButton(Row, 1, r);
		RecipeList->AddChild(B);
		RecipeButtons.Add(B);
		VisibleRecipes.Add(r);
	}
	if (!VisibleRecipes.Contains(SelectedRecipe))
	{
		SelectedRecipe = VisibleRecipes.Num() > 0 ? VisibleRecipes[0] : INDEX_NONE;
	}
	RefreshDetail();
}

void UAyCraftScreen::RefreshDetail()
{
	AAyWorkbench* WB = Workbench.Get();
	if (!WB || !DetailIngredients)
	{
		return;
	}
	const TArray<FAyRecipe>& Recipes = WB->GetRecipes();
	DetailIngredients->ClearChildren();
	if (!Recipes.IsValidIndex(SelectedRecipe))
	{
		DetailTitle->SetText(FText::GetEmpty());
		DetailDesc->SetText(FText::GetEmpty());
		return;
	}
	const FAyRecipe& R = Recipes[SelectedRecipe];
	DetailTitle->SetText(R.OutputCount > 1 ? FText::Format(LOCTEXT("TitleN", "{0} ×{1}"), NameOf(R.Output), R.OutputCount) : NameOf(R.Output));
	DetailDesc->SetText(R.Description);
	auto Line = [&](FName Item, int32 Need, bool bTool)
	{
		const int32 Have = Inventory.IsValid() ? Inventory->CountItem(Item) : 0;
		const bool bOk = Have >= Need;
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		if (UTexture2D* T = IconOf(Item)) { Icon->SetBrushFromTexture(T, false); }
		Icon->SetDesiredSizeOverride(FVector2D(32.f, 32.f));
		Row->AddChildToHorizontalBox(Icon)->SetPadding(FMargin(0.f, 2.f, 8.f, 2.f));
		const FText Label = bTool ? FText::Format(LOCTEXT("ToolLine", "Outil : {0}"), NameOf(Item))
			: FText::Format(LOCTEXT("IngLine", "{0}  {1} / {2}"), NameOf(Item), FText::AsNumber(Have), FText::AsNumber(Need));
		Row->AddChildToHorizontalBox(MakeText(Label, 15.f, bOk ? CsIvory : CsRed))->SetVerticalAlignment(VAlign_Center);
		DetailIngredients->AddChildToVerticalBox(Row);
	};
	for (const FAyIngredient& In : R.Inputs) { Line(In.Item, In.Count, false); }
	if (!R.Tool.IsNone()) { Line(R.Tool, 1, true); }
	const int32 Can = Inventory.IsValid() ? AyCraft::MaxCrafts(*Inventory, R) : 0;
	CraftButton->SetIsEnabled(Can > 0);
	Craft5Button->SetIsEnabled(Can > 1);
}

void UAyCraftScreen::OnClick(int32 Kind, int32 Index)
{
	UAyInventoryComponent* Inv = Inventory.Get();
	if (!Inv)
	{
		return;
	}
	switch (Kind)
	{
	case 0:
		if (SelectedSlot == INDEX_NONE)
		{
			if (!Inv->GetSlots()[Index].IsEmpty()) { SelectedSlot = Index; }
			if (Index < Inv->HotbarSize) { Inv->SetActiveSlot(Index); }
		}
		else
		{
			Inv->MoveSlot(SelectedSlot, Index);
			SelectedSlot = INDEX_NONE;
		}
		RefreshSlots();
		{
			const FAyItemStack& S = Inv->GetSlots()[Index];
			ItemNameText->SetText(S.IsEmpty() ? FText::GetEmpty() : NameOf(S.ItemId));
		}
		break;
	case 1:
		SelectedRecipe = Index;
		RefreshDetail();
		break;
	case 2:
		Tab = Index;
		SelectedRecipe = INDEX_NONE;
		RefreshRecipes();
		break;
	case 3:
	case 4:
		if (AAyWorkbench* WB = Workbench.Get(); WB && WB->GetRecipes().IsValidIndex(SelectedRecipe))
		{
			const FAyRecipe& R = WB->GetRecipes()[SelectedRecipe];
			const int32 Done = AyCraft::Craft(*Inv, R, Kind == 4 ? 5 : 1);
			if (Done > 0)
			{
				StatusText->SetText(FText::Format(LOCTEXT("Made", "Fabriqué : {0} ×{1}"), NameOf(R.Output), Done * R.OutputCount));
				StatusUntil = GetWorld() ? GetWorld()->GetRealTimeSeconds() + 2.5f : 0.f;
				if (WB->CraftSound) { UGameplayStatics::PlaySound2D(this, WB->CraftSound, 0.8f); }
			}
			RefreshSlots();
			RefreshRecipes();
		}
		break;
	default:
		break;
	}
}

void UAyCraftScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Inventory.IsValid() && Inventory->GetLastChangeTime() != LastSeenChange)
	{
		RefreshSlots();
		RefreshDetail();
	}
	if (StatusText && GetWorld() && GetWorld()->GetRealTimeSeconds() > StatusUntil)
	{
		StatusText->SetText(FText::GetEmpty());
	}
	for (int32 i = 0; i < SlotButtons.Num(); ++i)
	{
		if (SlotButtons[i]->HasKeyboardFocus() && Inventory.IsValid())
		{
			const FAyItemStack& S = Inventory->GetSlots()[i];
			ItemNameText->SetText(S.IsEmpty() ? FText::GetEmpty() : NameOf(S.ItemId));
			break;
		}
	}
}

FReply UAyCraftScreen::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::Escape || K == EKeys::Tab || K == EKeys::I || K == EKeys::E || K == EKeys::Gamepad_FaceButton_Right || K == EKeys::Gamepad_FaceButton_Top)
	{
		if (SelectedSlot != INDEX_NONE && K == EKeys::Gamepad_FaceButton_Right)
		{
			SelectedSlot = INDEX_NONE;
			RefreshSlots();
			return FReply::Handled();
		}
		OnCloseRequested.Broadcast();
		return FReply::Handled();
	}
	if ((K == EKeys::Gamepad_LeftShoulder || K == EKeys::Gamepad_RightShoulder) && Workbench.IsValid())
	{
		OnClick(2, (Tab + (K == EKeys::Gamepad_RightShoulder ? 1 : 2)) % 3);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

#undef LOCTEXT_NAMESPACE
