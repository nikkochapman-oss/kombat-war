#include "SBattlePanel.h"

#include "BattleStage.h"
#include "BattleWords.h"
#include "Brushes/SlateColorBrush.h"
#include "SBattleLabels.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor BoxColour(0.f, 0.f, 0.f, 0.75f);
	const FLinearColor ButtonColour(0.12f, 0.12f, 0.12f);
	const FLinearColor MarkedColour(0.1f, 0.3f, 0.75f);
	const FLinearColor DimColour(1.f, 1.f, 1.f, 0.45f);
	constexpr float FromEdge = 12.f;   // pixels between the boxes and the edge of the screen
	constexpr float Gap = 4.f;         // pixels between two things in a box
	constexpr float TextWidth = 380.f; // pixels after which words go on in the next line

	FSlateFontInfo Plain() { return FCoreStyle::GetDefaultFontStyle("Regular", 10); }
	FSlateFontInfo Small() { return FCoreStyle::GetDefaultFontStyle("Regular", 8); }
	FSlateFontInfo Bold() { return FCoreStyle::GetDefaultFontStyle("Bold", 12); }
	FSlateFontInfo Large() { return FCoreStyle::GetDefaultFontStyle("Bold", 24); }

	/** What the stage says now, or nothing at all once the stage is gone. */
	const FBattleScreen& ScreenOf(const TWeakObjectPtr<ABattleStage>& Stage)
	{
		static const FBattleScreen Nothing{};
		const ABattleStage* Battle = Stage.Get();
		return Battle ? Battle->Screen() : Nothing;
	}

	// What the screen says is read anew in every frame: the stage changes it whenever it likes.

	TAttribute<FText> Word(const TWeakObjectPtr<ABattleStage>& Stage, FString FBattleScreen::* Which)
	{
		return TAttribute<FText>::CreateLambda([Stage, Which] { return FText::FromString(ScreenOf(Stage).*Which); });
	}

	TAttribute<FSlateColor> Tone(const TWeakObjectPtr<ABattleStage>& Stage, EBattleTone FBattleScreen::* Which)
	{
		return TAttribute<FSlateColor>::CreateLambda([Stage, Which] { return FSlateColor(SBattleLabels::ColourOf(ScreenOf(Stage).*Which)); });
	}

	TAttribute<bool> Flag(const TWeakObjectPtr<ABattleStage>& Stage, bool FBattleScreen::* Which)
	{
		return TAttribute<bool>::CreateLambda([Stage, Which] { return ScreenOf(Stage).*Which; });
	}

	/** For a box that is there only while it has something to say. The mouse goes through it. */
	TAttribute<EVisibility> WhileSaid(const TWeakObjectPtr<ABattleStage>& Stage, FString FBattleScreen::* Which)
	{
		return TAttribute<EVisibility>::CreateLambda([Stage, Which] { return (ScreenOf(Stage).*Which).IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; });
	}

	TSharedRef<STextBlock> Words(const TAttribute<FText>& Text, const FSlateFontInfo& Font, const TAttribute<FSlateColor>& Colour = FSlateColor(FLinearColor::White))
	{
		return SNew(STextBlock).Text(Text).Font(Font).ColorAndOpacity(Colour).WrapTextAt(TextWidth);
	}

	TSharedRef<STextBlock> Words(const FString& Text, const FSlateFontInfo& Font, const TAttribute<FSlateColor>& Colour = FSlateColor(FLinearColor::White))
	{
		return Words(FText::FromString(Text), Font, Colour);
	}

	/** A dark box. It takes the mouse: what is under it on the field cannot be pointed at, and a press of a mouse button on it does not reach the field, where it would be a click or turn the view. */
	TSharedRef<SWidget> Box(const TSharedRef<SWidget>& Inside)
	{
		const auto TakePress = [](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); };
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(BoxColour)
			.Padding(2.f * Gap)
			.OnMouseButtonDown_Lambda(TakePress)
			.OnMouseDoubleClick_Lambda(TakePress)
			[ Inside ];
	}

	/** Plain grey that grows lighter under the mouse. The colour of each button is laid over it. */
	const FButtonStyle& ButtonLook()
	{
		static const FButtonStyle Look = FButtonStyle()
			.SetNormal(FSlateColorBrush(FLinearColor(0.35f, 0.35f, 0.35f)))
			.SetHovered(FSlateColorBrush(FLinearColor(0.6f, 0.6f, 0.6f)))
			.SetPressed(FSlateColorBrush(FLinearColor::White))
			.SetDisabled(FSlateColorBrush(FLinearColor(0.2f, 0.2f, 0.2f)));
		return Look;
	}

	/** A button of the panel. It never takes the keyboard: otherwise the keys of the game are dead after the first click, and Space and Enter press that button again. */
	TSharedRef<SButton> Button(const TSharedRef<SWidget>& Face, TFunction<void()> Press, TAttribute<bool> bMarked = false)
	{
		return SNew(SButton)
			.ButtonStyle(&ButtonLook())
			.IsFocusable(false)
			.ContentPadding(FMargin(2.f * Gap, Gap))
			.ButtonColorAndOpacity_Lambda([bMarked] { return FSlateColor(bMarked.Get() ? MarkedColour : ButtonColour); })
			.OnClicked_Lambda([Press = MoveTemp(Press)] { Press(); return FReply::Handled(); })
			[ Face ];
	}

	/** What a button does when it tells the stage something: nothing once the stage is gone. */
	TFunction<void()> Tell(const TWeakObjectPtr<ABattleStage>& Stage, TFunction<void(ABattleStage&)> What)
	{
		return [Stage, What = MoveTemp(What)] { if (ABattleStage* Battle = Stage.Get()) What(*Battle); };
	}

	/** The four missions, each on a button that begins it from the start. */
	TSharedRef<SWidget> MissionButtons(const TWeakObjectPtr<ABattleStage>& Stage)
	{
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (const kombat::TestMission Mission : BattleWords::Missions)
		{
			Row->AddSlot().AutoWidth().Padding(Gap / 2.f)
			[
				Button(Words(BattleWords::MissionName(Mission), Plain()), Tell(Stage, [Mission](ABattleStage& Battle) { Battle.Start(Mission, 0); }))
			];
		}
		return Row;
	}

	/** A thin bar that is filled as far as the fire that passes close to somebody presses on him, from 0 to 1. */
	TSharedRef<SWidget> PressureBar(float Pressure)
	{
		const FSlateBrush* Fill = FCoreStyle::Get().GetBrush("WhiteBrush");
		const float Share = FMath::Clamp(Pressure, 0.f, 1.f);
		return SNew(SBox).HeightOverride(3.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(Share)[ SNew(SImage).Image(Fill).ColorAndOpacity(FLinearColor(1.f, 0.6f, 0.2f)) ]
				+ SHorizontalBox::Slot().FillWidth(1.f - Share)[ SNew(SImage).Image(Fill).ColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.15f)) ]
			];
	}

	/** One of the group as a button: his name, his job, what he is doing, and the pressure on him. A click chooses him. */
	TSharedRef<SWidget> RowButton(const TWeakObjectPtr<ABattleStage>& Stage, const FBattleRow& Row, int32 Number)
	{
		const FSlateColor Colour = Row.bSpent ? DimColour : FLinearColor::White;
		const TSharedRef<SVerticalBox> Face = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[ Words(Row.Name, Bold(), Colour) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(2.f * Gap, 0.f, 0.f, 0.f)[ Words(Row.Job, Plain(), Colour) ]
			]
			+ SVerticalBox::Slot().AutoHeight()[ Words(Row.Status, Plain(), Colour) ];
		if (Row.Pressure >= 0.f) Face->AddSlot().AutoHeight().Padding(0.f, Gap / 2.f, 0.f, 0.f)[ PressureBar(Row.Pressure) ];
		return Button(Face, Tell(Stage, [Number](ABattleStage& Battle) { Battle.ChooseRow(Number); }), Row.bChosen);
	}

	/** Something the chosen one can do, as a button. One that cannot be used now is dimmed, and can still be pressed: the stage then says why. */
	TSharedRef<SWidget> ActionButton(const TWeakObjectPtr<ABattleStage>& Stage, const FBattleAction& Action, int32 Number)
	{
		const FSlateColor Colour = Action.WhyNot.IsEmpty() ? FLinearColor::White : DimColour;
		const TSharedRef<SButton> Made = Button(
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Words(Action.Title, Plain(), Colour) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.f * Gap, 0.f, 0.f, 0.f)[ Words(Action.Cost, Small(), Colour) ],
			Tell(Stage, [Number](ABattleStage& Battle) { Battle.TakeAction(Number); }),
			TAttribute<bool>::CreateLambda([Stage, Number, bNow = Action.bNow] { return bNow || ScreenOf(Stage).Aimed == Number; }));
		Made->SetToolTipText(FText::FromString(Action.WhyNot.IsEmpty() ? Action.Tip : Action.WhyNot));
		return Made;
	}
}

void SBattlePanel::Construct(const FArguments& InArgs)
{
	Stage = InArgs._Stage;
	GroupList = SNew(SVerticalBox);
	ActionList = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(Gap, Gap));
	FateList = SNew(SVerticalBox);

	const TSharedRef<SWidget> News = Box(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ Words(Word(Stage, &FBattleScreen::Round), Bold()) ]
		+ SVerticalBox::Slot().AutoHeight()[ Words(Word(Stage, &FBattleScreen::News), Plain()) ]
		+ SVerticalBox::Slot().AutoHeight()[ Words(Word(Stage, &FBattleScreen::Hint), Plain(), Tone(Stage, &FBattleScreen::HintTone)) ]);

	const TSharedRef<SButton> SkipButton = Button(Words(BattleWords::Say(EBattlePhrase::Skip), Plain()), Tell(Stage, [](ABattleStage& Battle) { Battle.Skip(); }));
	SkipButton->SetEnabled(Flag(Stage, &FBattleScreen::bPlaying));
	const TSharedRef<SWidget> Buttons = Box(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(Gap / 2.f)
			[
				Button(Words(BattleWords::Say(EBattlePhrase::Fast), Plain()), Tell(Stage, [](ABattleStage& Battle) { Battle.SetFast(!Battle.Screen().bFast); }), Flag(Stage, &FBattleScreen::bFast))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(Gap / 2.f)[ SkipButton ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(Gap / 2.f)
			[
				Button(Words(BattleWords::Say(EBattlePhrase::Briefing), Plain()), [this] { bBriefingOpen = !bBriefingOpen; }, TAttribute<bool>::CreateLambda([this] { return bBriefingOpen; }))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ MissionButtons(Stage) ]);

	const TSharedRef<SWidget> Briefing = Box(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ Words(Word(Stage, &FBattleScreen::Mission), Bold()) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, Gap)[ Words(Word(Stage, &FBattleScreen::Briefing), Plain()) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Button(Words(BattleWords::Say(EBattlePhrase::Close), Plain()), [this] { bBriefingOpen = false; }) ]);
	Briefing->SetVisibility(TAttribute<EVisibility>::CreateLambda([this] { return bBriefingOpen ? EVisibility::Visible : EVisibility::Collapsed; }));

	// The card comes and goes with the figure under the mouse. If it took the mouse where it comes up, that figure would be pointed at no longer.
	const TSharedRef<SWidget> Card = Box(Words(Word(Stage, &FBattleScreen::Card), Plain()));
	Card->SetVisibility(WhileSaid(Stage, &FBattleScreen::Card));

	const TSharedRef<SWidget> Banner = Box(Words(Word(Stage, &FBattleScreen::Banner), Large(), Tone(Stage, &FBattleScreen::BannerTone)));
	Banner->SetVisibility(WhileSaid(Stage, &FBattleScreen::Banner));

	// Once the battle is over there is no turn to end. In the place of that button is then the way back to the end, for whoever has put it aside.
	const TSharedRef<SButton> EndTurnButton = Button(Words(BattleWords::Say(EBattlePhrase::EndTurn), Bold()), Tell(Stage, [](ABattleStage& Battle) { Battle.EndTurn(); }));
	EndTurnButton->SetEnabled(Flag(Stage, &FBattleScreen::bCanOrder));
	EndTurnButton->SetVisibility(TAttribute<EVisibility>::CreateLambda([this] { return ScreenOf(Stage).bOver ? EVisibility::Collapsed : EVisibility::Visible; }));
	const TSharedRef<SButton> HowItEndedButton = Button(Words(BattleWords::Say(EBattlePhrase::HowItEnded), Bold()), [this] { bEndPutAside = false; });
	HowItEndedButton->SetVisibility(TAttribute<EVisibility>::CreateLambda([this] { return ScreenOf(Stage).bOver && bEndPutAside ? EVisibility::Visible : EVisibility::Collapsed; }));
	const TSharedRef<SWidget> Dock = Box(
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).MinDesiredWidth(220.f)[ Words(Word(Stage, &FBattleScreen::Who), Plain()) ] ]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(FromEdge, 0.f)[ ActionList.ToSharedRef() ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[ EndTurnButton ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[ HowItEndedButton ]);

	const TSharedRef<SWidget> End = Box(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Words(Word(Stage, &FBattleScreen::EndHeading), Large()) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Words(Word(Stage, &FBattleScreen::EndReason), Plain()) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, FromEdge)[ FateList.ToSharedRef() ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ MissionButtons(Stage) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, Gap, 0.f, 0.f)
		[
			Button(Words(BattleWords::Say(EBattlePhrase::LookAtTheField), Plain()), [this] { bEndPutAside = true; })
		]);
	End->SetVisibility(TAttribute<EVisibility>::CreateLambda([this] { return ScreenOf(Stage).bOver && !bEndPutAside ? EVisibility::Visible : EVisibility::Collapsed; }));

	// Only the boxes take the mouse. Everything that holds them lets it through to the field, and so does this widget itself.
	SetVisibility(EVisibility::SelfHitTestInvisible);
	ChildSlot
	[
		SNew(SOverlay)
		.Visibility_Lambda([this] { return Stage.IsValid() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FromEdge)
		[
			SNew(SVerticalBox)
			.Visibility(EVisibility::SelfHitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[ News ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, Gap, 0.f, 0.f)[ Box(GroupList.ToSharedRef()) ]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(FromEdge)
		[
			SNew(SVerticalBox)
			.Visibility(EVisibility::SelfHitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Buttons ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, Gap, 0.f, 0.f)[ Briefing ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, Gap, 0.f, 0.f)[ Card ]
		]
		// The banner stands across the middle of the upper third of the screen.
		+ SOverlay::Slot().HAlign(HAlign_Center)
		[
			SNew(SVerticalBox)
			.Visibility(EVisibility::SelfHitTestInvisible)
			+ SVerticalBox::Slot().FillHeight(1.f)
			+ SVerticalBox::Slot().AutoHeight()[ Banner ]
			+ SVerticalBox::Slot().FillHeight(5.f)
		]
		+ SOverlay::Slot().VAlign(VAlign_Bottom).Padding(FromEdge)[ Dock ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ End ]
	];
}

void SBattlePanel::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	const ABattleStage* Battle = Stage.Get();
	if (!Battle) return;

	const FBattleScreen& Told = Battle->Screen();
	if (Told.BattleNumber != BattleShown)
	{
		BattleShown = Told.BattleNumber;
		bBriefingOpen = true;
		bEndPutAside = false;
	}
	if (Battle->Version() == BuiltVersion) return;
	BuiltVersion = Battle->Version();

	GroupList->ClearChildren();
	for (int32 Number = 0; Number < Told.Group.Num(); ++Number)
	{
		GroupList->AddSlot().AutoHeight().Padding(0.f, Gap / 2.f)[ RowButton(Stage, Told.Group[Number], Number) ];
	}
	ActionList->ClearChildren();
	for (int32 Number = 0; Number < Told.Actions.Num(); ++Number)
	{
		ActionList->AddSlot()[ ActionButton(Stage, Told.Actions[Number], Number) ];
	}
	FateList->ClearChildren();
	for (const FString& Fate : Told.Fates)
	{
		FateList->AddSlot().AutoHeight()[ Words(Fate, Plain()) ];
	}
}
