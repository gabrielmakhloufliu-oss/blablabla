#include "UI/AyDisasterScreen.h"
#include "Disaster/AyDisasterDirector.h"
#include "Disaster/AyWeatherDirector.h"
#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "AyDisaster"

namespace AyDisasterStyle
{
	const FLinearColor Ivory(0.949f, 0.937f, 0.914f, 1.f);
	const FLinearColor DimGrey(0.62f, 0.64f, 0.66f, 1.f);
	const FLinearColor Accent(0.247f, 0.663f, 0.647f, 1.f);
	const FLinearColor Ember(0.95f, 0.45f, 0.16f, 1.f);
	const FLinearColor Panel(0.022f, 0.03f, 0.036f, 0.88f);
	enum : int32 { ActWeather = 0, ActDisaster = 10, ActLaser = 20, ActCalm = 21, ActClose = 22, ActRepair = 23 };
}
using namespace AyDisasterStyle;

void UAyDisasterClick::Clicked()
{
	if (UAyDisasterScreen* S = Screen.Get())
	{
		S->OnAction(Action);
	}
}

void UAyDisasterScreen::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	Sans = LoadObject<UFont>(nullptr, TEXT("/Game/UI/Fonts/F_InterRegular.F_InterRegular"));
	Serif = LoadObject<UFont>(nullptr, TEXT("/Game/UI/Fonts/F_CormorantSB.F_CormorantSB"));
	ClickSound = AyFX::Sound(TEXT("S_UI_Compass"));
}

UTextBlock* UAyDisasterScreen::MakeText(const FText& Text, UFont* InFont, float Size, const FLinearColor& Color)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(Text);
	if (InFont)
	{
		T->SetFont(FSlateFontInfo(InFont, FMath::RoundToInt(Size)));
	}
	T->SetColorAndOpacity(FSlateColor(Color));
	return T;
}

void UAyDisasterScreen::StyleButton(UButton* B, bool bSelected)
{
	FButtonStyle St = B->GetStyle();
	FSlateBrush N;
	N.DrawAs = ESlateBrushDrawType::RoundedBox;
	N.TintColor = FSlateColor(bSelected ? Accent.CopyWithNewOpacity(0.22f) : FLinearColor(1.f, 1.f, 1.f, 0.035f));
	N.OutlineSettings = FSlateBrushOutlineSettings(FVector4(6, 6, 6, 6), FSlateColor(bSelected ? Accent : Ivory.CopyWithNewOpacity(0.18f)), bSelected ? 1.5f : 1.f);
	N.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	FSlateBrush Hv = N;
	Hv.TintColor = FSlateColor(Accent.CopyWithNewOpacity(bSelected ? 0.32f : 0.14f));
	Hv.OutlineSettings.Color = FSlateColor(Accent);
	Hv.OutlineSettings.Width = 2.f;
	FSlateBrush Pr = Hv;
	Pr.TintColor = FSlateColor(Accent.CopyWithNewOpacity(0.4f));
	St.Normal = N; St.Hovered = Hv; St.Pressed = Pr; St.Disabled = N;
	St.NormalPadding = FMargin(14.f, 8.f); St.PressedPadding = FMargin(14.f, 9.f, 14.f, 7.f);
	B->SetStyle(St);
}

UButton* UAyDisasterScreen::MakeButton(const FText& Title, const FText& Sub, int32 Action, float MinWidth, UTextBlock** OutTitle)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	StyleButton(B, false);
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UTextBlock* T = MakeText(Title, Sans, 21.f, Ivory);
	T->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* S = V->AddChildToVerticalBox(T)) { S->SetHorizontalAlignment(HAlign_Center); }
	if (!Sub.IsEmpty())
	{
		UTextBlock* ST = MakeText(Sub, Sans, 14.f, DimGrey);
		ST->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* S = V->AddChildToVerticalBox(ST)) { S->SetHorizontalAlignment(HAlign_Center); S->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f)); }
	}
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetMinDesiredWidth(MinWidth);
	Size->SetContent(V);
	B->AddChild(Size);
	UAyDisasterClick* C = NewObject<UAyDisasterClick>(this);
	C->Screen = this;
	C->Action = Action;
	Clicks.Add(C);
	B->OnClicked.AddDynamic(C, &UAyDisasterClick::Clicked);
	if (OutTitle) { *OutTitle = T; }
	return B;
}

void UAyDisasterScreen::Setup()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	UBackgroundBlur* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
	Blur->SetBlurStrength(2.f);
	UBorder* Shade = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Shade->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.25f));
	Blur->AddChild(Shade);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Blur)) { S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); S->SetOffsets(FMargin(0.f)); }

	UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FSlateBrush CardBrush;
	CardBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	CardBrush.TintColor = FSlateColor(Panel);
	CardBrush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(14, 14, 14, 14), FSlateColor(Ivory.CopyWithNewOpacity(0.14f)), 1.f);
	CardBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	Card->SetBrush(CardBrush);
	Card->SetPadding(FMargin(40.f, 30.f, 40.f, 26.f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Card))
	{
		S->SetAnchors(FAnchors(0.5f, 0.5f));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetAutoSize(true);
	}
	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Card->SetContent(Col);

	UHorizontalBox* Head = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Textures/T_UI_Item_Compass.T_UI_Item_Compass")))
	{
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Icon->SetBrushFromTexture(Tex, false);
		USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		IconBox->SetWidthOverride(72.f);
		IconBox->SetHeightOverride(72.f);
		IconBox->SetContent(Icon);
		if (UHorizontalBoxSlot* HS = Head->AddChildToHorizontalBox(IconBox)) { HS->SetVerticalAlignment(VAlign_Center); HS->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f)); }
	}
	UVerticalBox* TitleCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	TitleCol->AddChildToVerticalBox(MakeText(LOCTEXT("Title", "Boussole des cataclysmes"), Serif, 40.f, Ivory));
	TitleCol->AddChildToVerticalBox(MakeText(LOCTEXT("Subtitle", "Le ciel, l'heure, et ce qui peut tomber dessus."), Sans, 16.f, DimGrey));
	if (UHorizontalBoxSlot* HS = Head->AddChildToHorizontalBox(TitleCol)) { HS->SetVerticalAlignment(VAlign_Center); }
	Col->AddChildToVerticalBox(Head)->SetPadding(FMargin(0.f, 0.f, 0.f, 22.f));

	auto Section = [&](const FText& Label)
	{
		UTextBlock* T = MakeText(Label, Sans, 14.f, Accent);
		Col->AddChildToVerticalBox(T)->SetPadding(FMargin(2.f, 6.f, 0.f, 8.f));
	};

	Section(LOCTEXT("Sky", "CIEL"));
	UHorizontalBox* Sky = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	const FText WeatherNames[4] = { LOCTEXT("Clear", "Jour clair"), LOCTEXT("Rain", "Pluie"), LOCTEXT("Snow", "Neige"), LOCTEXT("Storm", "Orage") };
	for (int32 i = 0; i < 4; ++i)
	{
		UButton* B = MakeButton(WeatherNames[i], FText::GetEmpty(), ActWeather + i, 150.f);
		WeatherButtons.Add(B);
		Sky->AddChildToHorizontalBox(B)->SetPadding(FMargin(i == 0 ? 0.f : 6.f, 0.f, i == 3 ? 0.f : 6.f, 0.f));
	}
	Col->AddChildToVerticalBox(Sky)->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));

	UHorizontalBox* HourRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock* HourLabel = MakeText(LOCTEXT("Hour", "Heure"), Sans, 19.f, Ivory);
	if (UHorizontalBoxSlot* HS = HourRow->AddChildToHorizontalBox(HourLabel)) { HS->SetVerticalAlignment(VAlign_Center); HS->SetPadding(FMargin(2.f, 0.f, 18.f, 0.f)); }
	HourSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
	HourSlider->SetMinValue(0.f);
	HourSlider->SetMaxValue(24.f);
	HourSlider->SetStepSize(0.25f);
	HourSlider->RequiresControllerLock = false;
	HourSlider->SetSliderBarColor(Ivory.CopyWithNewOpacity(0.3f));
	HourSlider->SetSliderHandleColor(Accent);
	if (AAyWeatherDirector* W = AAyWeatherDirector::Get(this)) { HourSlider->SetValue(W->GetHour()); }
	HourSlider->OnValueChanged.AddDynamic(this, &UAyDisasterScreen::OnHourChanged);
	USizeBox* SliderSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	SliderSize->SetWidthOverride(470.f);
	SliderSize->SetHeightOverride(36.f);
	SliderSize->SetContent(HourSlider);
	if (UHorizontalBoxSlot* HS = HourRow->AddChildToHorizontalBox(SliderSize)) { HS->SetVerticalAlignment(VAlign_Center); }
	HourText = MakeText(FText::GetEmpty(), Sans, 19.f, Ivory);
	USizeBox* HourBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	HourBox->SetWidthOverride(100.f);
	HourBox->SetContent(HourText);
	HourText->SetJustification(ETextJustify::Right);
	if (UHorizontalBoxSlot* HS = HourRow->AddChildToHorizontalBox(HourBox)) { HS->SetVerticalAlignment(VAlign_Center); HS->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f)); }
	Col->AddChildToVerticalBox(HourRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 22.f));

	Section(LOCTEXT("Disasters", "CATACLYSMES  ·  choisis, vise, clique"));
	UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass());
	Grid->SetSlotPadding(FMargin(6.f));
	struct FEntry { FText T, S; EAyDisaster D; };
	const FEntry Entries[4] = {
		{ LOCTEXT("Tornado", "Tornade"), LOCTEXT("TornadoSub", "naît là-bas, vient vers toi par les vallées"), EAyDisaster::Tornado },
		{ LOCTEXT("Meteor", "Météorite"), LOCTEXT("MeteorSub", "explosion, cratère, feu et lave"), EAyDisaster::Meteor },
		{ LOCTEXT("Lightning", "Foudre"), LOCTEXT("LightningSub", "embrase la forêt en quelques secondes"), EAyDisaster::Lightning },
		{ LOCTEXT("Tsunami", "Tsunami"), LOCTEXT("TsunamiSub", "une vague géante remplit la vallée"), EAyDisaster::Tsunami } };
	for (int32 i = 0; i < 4; ++i)
	{
		UButton* B = MakeButton(Entries[i].T, Entries[i].S, ActDisaster + (int32)Entries[i].D, 320.f);
		if (UUniformGridSlot* GS = Grid->AddChildToUniformGrid(B, i / 2, i % 2)) { GS->SetHorizontalAlignment(HAlign_Fill); GS->SetVerticalAlignment(VAlign_Fill); }
		if (i == 0) { FirstFocus = B; }
	}
	Col->AddChildToVerticalBox(Grid)->SetPadding(FMargin(-6.f, 0.f, -6.f, 16.f));

	UHorizontalBox* Tools = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock* LaserTitle = nullptr;
	LaserButton = MakeButton(FText::GetEmpty(), LOCTEXT("LaserSub", "tranche le sol et les montagnes"), ActLaser, 230.f, &LaserTitle);
	LaserText = LaserTitle;
	Tools->AddChildToHorizontalBox(LaserButton)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
	UButton* Calm = MakeButton(LOCTEXT("Calm", "Tout apaiser"), LOCTEXT("CalmSub", "vent, feu, eau et lave"), ActCalm, 170.f);
	Tools->AddChildToHorizontalBox(Calm)->SetPadding(FMargin(6.f, 0.f, 6.f, 0.f));
	UButton* Repair = MakeButton(LOCTEXT("Repair", "Réparer le sol"), LOCTEXT("RepairSub", "rebouche cratères et entailles"), ActRepair, 200.f);
	Tools->AddChildToHorizontalBox(Repair)->SetPadding(FMargin(6.f, 0.f, 6.f, 0.f));
	UButton* Close = MakeButton(LOCTEXT("Close", "Fermer"), LOCTEXT("CloseSub", "Échap · B"), ActClose, 120.f);
	Tools->AddChildToHorizontalBox(Close)->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
	Col->AddChildToVerticalBox(Tools)->SetHorizontalAlignment(HAlign_Center);

	RefreshState();
	OnHourChanged(HourSlider->GetValue());
	if (FirstFocus) { FirstFocus->SetKeyboardFocus(); }
}

void UAyDisasterScreen::RefreshState()
{
	const AAyWeatherDirector* W = AAyWeatherDirector::Get(this);
	for (int32 i = 0; i < WeatherButtons.Num(); ++i)
	{
		StyleButton(WeatherButtons[i], W && (int32)W->GetWeather() == i);
	}
	const AAyDisasterDirector* D = AAyDisasterDirector::Get(this);
	const bool bLaser = D && D->bLaserEnabled;
	if (LaserText)
	{
		LaserText->SetText(bLaser ? LOCTEXT("LaserOn", "Laser (clic droit) : oui") : LOCTEXT("LaserOff", "Laser (clic droit) : non"));
	}
	if (LaserButton) { StyleButton(LaserButton, bLaser); }
}

void UAyDisasterScreen::OnHourChanged(float Value)
{
	if (AAyWeatherDirector* W = AAyWeatherDirector::Get(this)) { W->SetHour(Value); }
	const int32 Minutes = FMath::RoundToInt(FMath::Fmod(Value, 24.f) * 60.f) % (24 * 60);
	if (HourText)
	{
		HourText->SetText(FText::FromString(FString::Printf(TEXT("%d h %02d"), Minutes / 60, Minutes % 60)));
	}
}

void UAyDisasterScreen::OnAction(int32 Action)
{
	if (ClickSound) { UGameplayStatics::PlaySound2D(this, ClickSound, 0.6f, FMath::FRandRange(0.95f, 1.05f)); }
	AAyDisasterDirector* D = AAyDisasterDirector::Get(this);
	if (Action >= ActWeather && Action < ActWeather + 4)
	{
		if (AAyWeatherDirector* W = AAyWeatherDirector::Get(this)) { W->SetWeather((EAyWeather)(Action - ActWeather)); }
		RefreshState();
		return;
	}
	if (Action > ActDisaster && Action <= ActDisaster + (int32)EAyDisaster::Tsunami)
	{
		if (D) { D->Arm((EAyDisaster)(Action - ActDisaster)); }
		OnCloseRequested.Broadcast();
		return;
	}
	if (Action == ActLaser && D)
	{
		D->bLaserEnabled = !D->bLaserEnabled;
		RefreshState();
		return;
	}
	if (Action == ActCalm && D)
	{
		D->CalmAll();
		if (AAyWeatherDirector* W = AAyWeatherDirector::Get(this)) { W->SetWeather(EAyWeather::Clear); }
		RefreshState();
		return;
	}
	if (Action == ActRepair && D)
	{
		D->RepairTerrain();
		return;
	}
	if (Action == ActClose)
	{
		OnCloseRequested.Broadcast();
	}
}

FReply UAyDisasterScreen::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::Escape || K == EKeys::B || K == EKeys::Tab || K == EKeys::Gamepad_FaceButton_Right)
	{
		OnCloseRequested.Broadcast();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

#undef LOCTEXT_NAMESPACE
