#include "UI/AyManualScreen.h"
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
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "AyManual"

namespace AyManualStyle
{
	const FLinearColor Ink(0.075f, 0.045f, 0.025f, 1.f);
	const FLinearColor InkSoft(0.16f, 0.10f, 0.06f, 1.f);
	const FLinearColor RedInk(0.36f, 0.07f, 0.03f, 1.f);
	constexpr float BookW = 1560.f, BookH = 878.f;
}
using namespace AyManualStyle;

void UAyManualClick::Clicked()
{
	if (UAyManualScreen* S = Screen.Get())
	{
		S->Turn(Delta);
	}
}

TArray<FAyManualPage> UAyManualScreen::Pages()
{
	auto P = [](const FText& T, const FText& B, const TCHAR* Img, const FText& C)
	{
		FAyManualPage X;
		X.Title = T;
		X.Body = B;
		X.Image = FString::Printf(TEXT("/Game/UI/Textures/Manual/T_UI_Manual_%s.T_UI_Manual_%s"), Img, Img);
		X.Caption = C;
		return X;
	};
	return {
		P(LOCTEXT("T0", "Manuel du bâtisseur"),
		  LOCTEXT("B0", "Tout ce qui t'entoure peut se creuser, se porter, se tailler et se reposer ailleurs.\n\n"
			"Ce carnet explique chaque outil, puis comment monter une maison de pierre, de bois ou de terre, pierre après pierre.\n\n"
			"Tourne les pages avec les flèches, Q et D, ou les gâchettes hautes de la manette. Échap ou Tab referment le livre."),
		  TEXT("House"), LOCTEXT("C0", "Une maison de pierre de taille, construite avec les pièces de ce manuel.")),
		P(LOCTEXT("T1", "Tes outils"),
		  LOCTEXT("B1", "La barre du bas porte tes outils : choisis-les avec 1 à 0, la molette ou les gâchettes hautes. "
			"Le clic (ou la gâchette droite) utilise l'objet en main ; garde-le enfoncé pour enchaîner.\n\n"
			"Tab ouvre le sac : choisis une case puis une autre pour ranger.\n\n"
			"L'établi, au départ, montre toutes les recettes (E) : planches, poutres, cordes, briques, portes, fenêtres et les outils eux-mêmes."),
		  TEXT("Bench"), LOCTEXT("C1", "L'établi : à gauche le sac, à droite les recettes et ce qu'il te manque.")),
		P(LOCTEXT("T2", "Creuser à la pelle"),
		  LOCTEXT("B2", "Vise le sol et clique : chaque coup emporte environ trois pelletées. La terre arrachée laisse un trou aux bords déchirés.\n\n"
			"Le sol est fait de couches : humus puis terre dans les prés, gravier plus bas, roche vers trois mètres. Sur les rives tu trouves "
			"gravier et sable, du sable dans le désert, de la neige dans la taïga, de l'argile sous la terre sèche.\n\n"
			"La pelle s'arrête sur la roche : prends la pioche."),
		  TEXT("Dig"), LOCTEXT("C2", "Un trou dans la prairie : les parois s'éboulent un peu, comme dans la vraie terre.")),
		P(LOCTEXT("T3", "Verser, combler, entasser"),
		  LOCTEXT("B3", "Mets en main de la terre, du sable, du gravier, de l'argile ou de la neige, vise et clique : trois pelletées "
			"volent et forment un tas.\n\n"
			"Chaque matière s'éboule à sa façon : le sable s'étale (33°), le gravier un peu moins (37°), la terre tient mieux (42°), "
			"l'argile se dresse (50°). Les tas voisins se rejoignent.\n\n"
			"Verse dans un trou pour le combler, ou entasse pour faire une butte, une digue, une rampe."),
		  TEXT("Sand"), LOCTEXT("C3", "Un tas de sable versé à côté d'un trou.")),
		P(LOCTEXT("T4", "Aplanir au râteau"),
		  LOCTEXT("B4", "Avant de bâtir, mets le sol de niveau.\n\n"
			"Le premier coup de râteau fixe la hauteur visée. Les coups suivants raclent ce qui dépasse (tu le récupères) "
			"et comblent les creux avec la terre de ton sac.\n\n"
			"Pour une fondation, vise le point le plus haut du terrain, puis passe le râteau tout autour, en tenant le clic."),
		  TEXT("Rake"), LOCTEXT("C4", "Un replat préparé au râteau : la base d'une maison bien droite.")),
		P(LOCTEXT("T5", "L'eau"),
		  LOCTEXT("B5", "Le seau puise dans un lac, une rivière ou un trou rempli : vise l'eau et clique.\n\n"
			"Plein, il se verse là où tu regardes. L'eau descend vers le point le plus bas : un trou devient une mare, "
			"la terre mouillée fonce et coule en boue.\n\n"
			"Creuse près d'une rivière : la nappe remonte et remplit le trou toute seule. L'eau sert aussi aux briques d'adobe."),
		  TEXT("Water"), LOCTEXT("C5", "Une mare creusée puis remplie au seau.")),
		P(LOCTEXT("T6", "La pierre"),
		  LOCTEXT("B6", "La pioche entame la roche du sol, plus lentement que la terre, et donne des pierres brutes.\n\n"
			"Elle casse aussi les rochers : quelques coups, des éclats, puis le bloc éclate en pierres qui roulent autour. "
			"Parfois un silex ou un quartz, utiles aux outils.\n\n"
			"Les pierres brutes se posent telles quelles (murets en pierre sèche) ou se taillent au ciseau."),
		  TEXT("Rock"), LOCTEXT("C6", "Un rocher éclaté : les pierres brutes se ramassent au marteau.")),
		P(LOCTEXT("T7", "Poser des pièces"),
		  LOCTEXT("B7", "Mets une pièce en main : une silhouette montre où elle ira, blanche si c'est possible, rouge sinon.\n\n"
			"R la fait tourner d'un quart de tour, T l'incline (planches, poutres, bardeaux). Visée sur une autre pièce, "
			"elle s'aligne sur sa face, par demi-pièce : les assises se décalent d'elles-mêmes, les rondins s'encochent.\n\n"
			"Garde le clic et balaie du regard : les pièces se rangent bord à bord."),
		  TEXT("Ghost"), LOCTEXT("C7", "Un mur de rondins encochés et la silhouette du suivant.")),
		P(LOCTEXT("T8", "Tailler et démonter"),
		  LOCTEXT("B8", "La scie refend un rondin posé en quatre planches, plus de l'écorce pour les cordes. Une planche sciée donne deux manches.\n\n"
			"Le ciseau taille une pierre brute posée en pierre de taille, bien d'équerre.\n\n"
			"Le marteau démonte n'importe quelle pièce et te la rend : rien n'est perdu."),
		  TEXT("Saw"), LOCTEXT("C8", "Un rondin scié en planches, sur place.")),
		P(LOCTEXT("T9", "Bâtir une maison (1/2)"),
		  LOCTEXT("B9", "1. Choisis un replat près de l'eau et des arbres ; aplanis un carré de trois mètres au râteau.\n\n"
			"2. Fondation : deux assises de pierres de taille, à moitié enterrées.\n\n"
			"3. Murs : croise les pierres aux angles, une assise sur deux, et laisse un mètre libre pour la porte. "
			"Dix assises font deux mètres cinquante.\n\n"
			"4. Plante deux poutres debout (T) de chaque côté de l'ouverture, puis pose la porte entre elles. E l'ouvre."),
		  TEXT("HouseFront"), LOCTEXT("C9", "La façade : assises décalées, montants de bois, porte à écharpe.")),
		P(LOCTEXT("T10", "Bâtir une maison (2/2)"),
		  LOCTEXT("B10", "5. Plancher : des planches bord à bord sur la terre aplanie.\n\n"
			"6. Charpente : une poutre faîtière au sommet, des chevrons inclinés à 30° (T) de la faîtière aux murs.\n\n"
			"7. Toit : des panneaux de bardeaux inclinés à 30°, de la faîtière vers le bas, en débordant des murs.\n\n"
			"8. Ferme les pignons avec des planches couchées. En bois, le même plan se monte en rondins encochés.\n\n"
			"Pressé ? La maison en kit (établi) se pose d'un clic et se monte toute seule."),
		  TEXT("HouseRoof"), LOCTEXT("C10", "Le toit de bardeaux posé sur la faîtière et les chevrons.")),
		P(LOCTEXT("T11", "Où trouver quoi"),
		  LOCTEXT("B11", "Bois : abats les arbres à la hache. Planches et poutres à la scie.\n"
			"Pierre : roche et rochers à la pioche.\nSable et gravier : rives, dunes, éboulis.\n"
			"Argile : sous la terre sèche, parfois sous les prés.\nNeige : taïga ; fondue dans le seau, elle donne de l'eau.\n"
			"Silex, quartz : au sol, dans les rochers.\n\n"
			"Tes trous, tes tas et tes constructions sont sauvegardés tout seuls."),
		  TEXT("Logs"), LOCTEXT("C11", "Au travail : il y a toujours une pierre de plus à poser.")),
	};
}

void UAyManualScreen::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	SerifBold = LoadObject<UFont>(nullptr, TEXT("/Game/UI/Fonts/F_CormorantSB.F_CormorantSB"));
	Serif = SerifBold;
	PageSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Craft/S_PageTurn.S_PageTurn"));
}

UTextBlock* UAyManualScreen::MakeText(const FText& Text, UFont* InFont, float Size, const FLinearColor& Color)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(Text);
	if (InFont)
	{
		T->SetFont(FSlateFontInfo(InFont, FMath::RoundToInt(Size)));
	}
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetAutoWrapText(true);
	return T;
}

void UAyManualScreen::Setup()
{
	Content = Pages();
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	UBackgroundBlur* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass());
	Blur->SetBlurStrength(5.f);
	UBorder* Shade = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Shade->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	Blur->AddChild(Shade);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Blur))
	{
		S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		S->SetOffsets(FMargin(0.f));
	}
	USizeBox* BookSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	BookSize->SetWidthOverride(BookW);
	BookSize->SetHeightOverride(BookH);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(BookSize))
	{
		S->SetAnchors(FAnchors(0.5f, 0.5f));
		S->SetAlignment(FVector2D(0.5f, 0.52f));
		S->SetAutoSize(true);
	}
	UOverlay* Book = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	BookSize->SetContent(Book);
	UImage* Paper = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Textures/T_UI_ManualBook.T_UI_ManualBook")))
	{
		Paper->SetBrushFromTexture(Tex, false);
	}
	else
	{
		Paper->SetColorAndOpacity(FLinearColor(0.82f, 0.74f, 0.58f, 1.f));
	}
	if (UOverlaySlot* OS = Book->AddChildToOverlay(Paper)) { OS->SetHorizontalAlignment(HAlign_Fill); OS->SetVerticalAlignment(VAlign_Fill); }

	UHorizontalBox* Spread = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UOverlaySlot* OS = Book->AddChildToOverlay(Spread))
	{
		OS->SetHorizontalAlignment(HAlign_Fill);
		OS->SetVerticalAlignment(VAlign_Fill);
		OS->SetPadding(FMargin(BookW * 0.085f, BookH * 0.1f, BookW * 0.085f, BookH * 0.11f));
	}
	UVerticalBox* Left = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UHorizontalBoxSlot* HS = Spread->AddChildToHorizontalBox(Left)) { HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetPadding(FMargin(10.f, 0.f, 60.f, 0.f)); }
	TitleText = MakeText(FText::GetEmpty(), SerifBold, 40.f, RedInk);
	Left->AddChildToVerticalBox(TitleText)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	UBorder* Rule = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Rule->SetBrushColor(InkSoft.CopyWithNewOpacity(0.5f));
	USizeBox* RuleSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	RuleSize->SetHeightOverride(1.5f);
	RuleSize->SetWidthOverride(220.f);
	RuleSize->SetContent(Rule);
	if (UVerticalBoxSlot* VS = Left->AddChildToVerticalBox(RuleSize)) { VS->SetHorizontalAlignment(HAlign_Left); VS->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f)); }
	BodyText = MakeText(FText::GetEmpty(), Serif, 21.f, Ink);
	BodyText->SetLineHeightPercentage(1.12f);
	Left->AddChildToVerticalBox(BodyText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	FolioText = MakeText(FText::GetEmpty(), Serif, 18.f, InkSoft);
	FolioText->SetJustification(ETextJustify::Center);
	Left->AddChildToVerticalBox(FolioText);

	UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UHorizontalBoxSlot* HS = Spread->AddChildToHorizontalBox(Right)) { HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HS->SetPadding(FMargin(60.f, 30.f, 10.f, 0.f)); }
	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetBrushColor(InkSoft.CopyWithNewOpacity(0.85f));
	Frame->SetPadding(FMargin(4.f));
	USizeBox* PicSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	PicSize->SetWidthOverride(560.f);
	PicSize->SetHeightOverride(315.f);
	Picture = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	PicSize->SetContent(Picture);
	Frame->SetContent(PicSize);
	if (UVerticalBoxSlot* VS = Right->AddChildToVerticalBox(Frame)) { VS->SetHorizontalAlignment(HAlign_Center); VS->SetPadding(FMargin(0.f, 20.f, 0.f, 14.f)); }
	CaptionText = MakeText(FText::GetEmpty(), Serif, 20.f, InkSoft);
	CaptionText->SetJustification(ETextJustify::Center);
	Right->AddChildToVerticalBox(CaptionText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UHorizontalBox* Nav = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* VS = Right->AddChildToVerticalBox(Nav)) { VS->SetHorizontalAlignment(HAlign_Center); }
	auto NavButton = [&](const FText& Label, int32 Delta) -> UButton*
	{
		UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle St = B->GetStyle();
		FSlateBrush N; N.DrawAs = ESlateBrushDrawType::RoundedBox; N.TintColor = FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
		N.OutlineSettings = FSlateBrushOutlineSettings(FVector4(4, 4, 4, 4), FSlateColor(InkSoft.CopyWithNewOpacity(0.35f)), 1.f);
		N.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		FSlateBrush Hv = N; Hv.TintColor = FSlateColor(InkSoft.CopyWithNewOpacity(0.12f));
		Hv.OutlineSettings.Color = FSlateColor(RedInk);
		St.Normal = N; St.Hovered = Hv; St.Pressed = Hv; St.Disabled = N;
		St.NormalPadding = FMargin(14.f, 4.f); St.PressedPadding = FMargin(14.f, 4.f);
		B->SetStyle(St);
		UTextBlock* L = MakeText(Label, SerifBold, 22.f, Ink);
		L->SetAutoWrapText(false);
		B->AddChild(L);
		UAyManualClick* C = NewObject<UAyManualClick>(this);
		C->Screen = this;
		C->Delta = Delta;
		Clicks.Add(C);
		B->OnClicked.AddDynamic(C, &UAyManualClick::Clicked);
		Nav->AddChildToHorizontalBox(B)->SetPadding(FMargin(10.f, 0.f));
		return B;
	};
	PrevButton = NavButton(LOCTEXT("Prev", "‹  Précédent"), -1);
	NextButton = NavButton(LOCTEXT("Next", "Suivant  ›"), 1);
	Page = 0;
	Show();
	NextButton->SetKeyboardFocus();
}

void UAyManualScreen::Show()
{
	if (!Content.IsValidIndex(Page))
	{
		return;
	}
	const FAyManualPage& P = Content[Page];
	TitleText->SetText(P.Title);
	BodyText->SetText(P.Body);
	CaptionText->SetText(P.Caption);
	FolioText->SetText(FText::Format(LOCTEXT("Folio", "— {0} / {1} —"), FText::AsNumber(Page + 1), FText::AsNumber(Content.Num())));
	if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *P.Image))
	{
		Picture->SetBrushFromTexture(Tex, false);
		Picture->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		Picture->SetVisibility(ESlateVisibility::Hidden);
	}
	PrevButton->SetIsEnabled(Page > 0);
	NextButton->SetIsEnabled(Page < Content.Num() - 1);
}

void UAyManualScreen::Turn(int32 Delta)
{
	const int32 New = FMath::Clamp(Page + Delta, 0, Content.Num() - 1);
	if (New == Page)
	{
		return;
	}
	Page = New;
	Show();
	if (PageSound)
	{
		UGameplayStatics::PlaySound2D(this, PageSound, 0.7f, FMath::FRandRange(0.95f, 1.05f));
	}
}

FReply UAyManualScreen::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::Escape || K == EKeys::Tab || K == EKeys::Gamepad_FaceButton_Right || K == EKeys::Gamepad_FaceButton_Top)
	{
		OnCloseRequested.Broadcast();
		return FReply::Handled();
	}
	if (K == EKeys::Right || K == EKeys::D || K == EKeys::Gamepad_RightShoulder || K == EKeys::Gamepad_DPad_Right)
	{
		Turn(1);
		return FReply::Handled();
	}
	if (K == EKeys::Left || K == EKeys::Q || K == EKeys::A || K == EKeys::Gamepad_LeftShoulder || K == EKeys::Gamepad_DPad_Left)
	{
		Turn(-1);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

#undef LOCTEXT_NAMESPACE
