#include "SBattleLabels.h"

#include "BattleGround.h"
#include "BattleStage.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Figure.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "SceneView.h"
#include "Styling/CoreStyle.h"

namespace
{
	constexpr double NearestDrawn = 100.0; // cm in front of the camera. What is nearer, or behind it, would land far outside any screen
	constexpr float DashAndGap = 7.f;      // pixels each
	constexpr int32 PointsOfCircle = 32;
	constexpr double ChosenRing = 120.0;   // cm
	constexpr float NoteRise = 40.f;       // pixels over the life of a note
	constexpr float StreakShare = 0.1f;    // of the way of a round
	constexpr float TagGap = 2.f;          // pixels between the parts of a tag
	const FVector2f HullBar(40.f, 4.f);

	/** Draws places of the world flat on the widget, as the player's camera sees them in this frame. Words and bars lie over all lines. */
	class FPainter
	{
	public:
		FPainter(const FSceneViewProjectionData& Projection, const FGeometry& InGeometry, FSlateWindowElementList& InElements, int32 InLayer)
			: ToScreen(Projection.ComputeViewProjectionMatrix())
			, ViewRect(Projection.GetConstrainedViewRect())
			, Geometry(InGeometry)
			, Elements(InElements)
			, Layer(InLayer)
			, Measure(FSlateApplication::Get().GetRenderer()->GetFontMeasureService())
		{
		}

		/** Where a place of the world is on the widget, or nothing if it is not in front of the camera. */
		TOptional<FVector2f> OnWidget(const FVector& Place) const
		{
			if (Ahead(Place) < NearestDrawn) return {};
			return Flat(Place);
		}

		/** A line through places of the world. It is cut where it goes behind the camera. */
		void Line(TConstArrayView<FVector> Places, const FLinearColor& Colour, float Width, bool bDashed = false) const
		{
			TArray<FVector2f> Run;
			double AheadBefore = 0.0;
			for (int32 Index = 0; Index < Places.Num(); ++Index)
			{
				const double AheadNow = Ahead(Places[Index]);
				const bool bInFront = AheadNow >= NearestDrawn;
				if (Index > 0 && bInFront != (AheadBefore >= NearestDrawn))
				{
					Run.Add(Flat(FMath::Lerp(Places[Index - 1], Places[Index], (AheadBefore - NearestDrawn) / (AheadBefore - AheadNow))));
				}
				if (bInFront) Run.Add(Flat(Places[Index]));
				else Stroke(Run, Colour, Width, bDashed);
				AheadBefore = AheadNow;
			}
			Stroke(Run, Colour, Width, bDashed);
		}

		/** A level circle round a place of the world, in cm. */
		void Circle(const FVector& Centre, double Radius, const FLinearColor& Colour, float Width) const
		{
			TArray<FVector, TInlineAllocator<PointsOfCircle + 1>> Places;
			for (int32 Point = 0; Point <= PointsOfCircle; ++Point)
			{
				const double Angle = UE_DOUBLE_TWO_PI * Point / PointsOfCircle;
				Places.Add(Centre + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Radius);
			}
			Line(Places, Colour, Width);
		}

		FVector2f SizeOf(const FString& Text, const FSlateFontInfo& Font) const
		{
			return UE::Slate::CastToVector2f(Measure->Measure(Text, Font));
		}

		/** Words with their top left corner at a point of the widget, over a dark shadow so that they read on any ground. */
		void Write(const FString& Text, const FVector2f& TopLeft, const FSlateFontInfo& Font, const FLinearColor& Colour) const
		{
			const FLinearColor Shadow(0.f, 0.f, 0.f, Colour.A);
			FSlateDrawElement::MakeText(Elements, Layer + 1, Geometry.ToOffsetPaintGeometry(TopLeft + FVector2f(1.f, 1.f)), Text, Font, ESlateDrawEffect::None, Shadow);
			FSlateDrawElement::MakeText(Elements, Layer + 1, Geometry.ToOffsetPaintGeometry(TopLeft), Text, Font, ESlateDrawEffect::None, Colour);
		}

		/** A filled box on the widget. */
		void Bar(const FVector2f& TopLeft, const FVector2f& Size, const FLinearColor& Colour) const
		{
			FSlateDrawElement::MakeBox(Elements, Layer + 1, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Colour);
		}

	private:
		/** How far in front of the camera a place is, in cm. Below 0 it is behind it. */
		double Ahead(const FVector& Place) const
		{
			return ToScreen.TransformFVector4(FVector4(Place, 1.0)).W;
		}

		/** Where a place in front of the camera is on the widget: the pixel of the viewport, in the widget's own measure. */
		FVector2f Flat(const FVector& Place) const
		{
			FVector2D Pixel = FVector2D::ZeroVector;
			FSceneView::ProjectWorldToScreen(Place, ViewRect, ToScreen, Pixel);
			return FVector2f(Pixel / Geometry.Scale);
		}

		/** Draws the points gathered so far as one line, and empties them. */
		void Stroke(TArray<FVector2f>& Run, const FLinearColor& Colour, float Width, bool bDashed) const
		{
			if (bDashed) FSlateDrawElement::MakeDashedLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Run), ESlateDrawEffect::None, Colour, Width, DashAndGap);
			else FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Run), ESlateDrawEffect::None, Colour, true, Width);
			Run.Reset();
		}

		const FMatrix ToScreen;
		const FIntRect ViewRect;
		const FGeometry& Geometry;
		FSlateWindowElementList& Elements;
		const int32 Layer; // of the lines. Words and bars are one above
		const TSharedRef<FSlateFontMeasure> Measure;
	};

	void DrawLine(const FPainter& Painter, const FGroundLine& Line)
	{
		if (!Line.bPieces)
		{
			Painter.Line(Line.Points, Line.Colour, Line.Width, Line.bDashed);
			return;
		}
		for (int32 First = 0; First + 1 < Line.Points.Num(); First += 2)
		{
			Painter.Line(MakeConstArrayView(&Line.Points[First], 2), Line.Colour, Line.Width, Line.bDashed);
		}
	}

	/** A streak: from the place the round has reached back over a tenth of its way. */
	void DrawTracer(const FPainter& Painter, const FTracer& Tracer)
	{
		const float Reached = FMath::Clamp(Tracer.Age / Tracer.Seconds, 0.f, 1.f);
		const auto PlaceAt = [&Tracer](float Share) { return FMath::Lerp(Tracer.From, Tracer.To, Share) + FVector(0.0, 0.0, Tracer.Arc * 4.f * Share * (1.f - Share)); };
		Painter.Line({ PlaceAt(FMath::Max(0.f, Reached - StreakShare)), PlaceAt(Reached) }, Tracer.Colour, Tracer.Width);
	}

	/** A ring that grows to its radius and fades. */
	void DrawBlast(const FPainter& Painter, const FBlast& Blast)
	{
		const float Grown = FMath::Clamp(Blast.Age / Blast.Seconds, 0.f, 1.f);
		Painter.Circle(Blast.Place, Blast.Radius * Grown, FLinearColor(1.f, 0.75f, 0.3f, 1.f - Grown), 3.f);
	}

	FLinearColor NameColour(const FBattleTag& Tag)
	{
		if (Tag.bChosen) return FLinearColor::White;
		if (Tag.bBody) return FLinearColor(0.7f, 0.7f, 0.7f);
		return Tag.Side == EBattleSide::Players ? FLinearColor(0.75f, 0.87f, 1.f) : Tag.Side == EBattleSide::Allies ? FLinearColor(0.7f, 0.95f, 0.85f) : FLinearColor(1.f, 0.72f, 0.65f);
	}

	/** The name of a figure and what belongs to it, one below the other, ending at a point of the widget: the name with the odds beside it, the hull, the state. */
	void DrawTag(const FPainter& Painter, const FBattleTag& Tag, const FVector2f& Foot)
	{
		const FSlateFontInfo NameFont = FCoreStyle::GetDefaultFontStyle("Bold", Tag.bChosen ? 12 : 10);
		const FSlateFontInfo StateFont = FCoreStyle::GetDefaultFontStyle("Regular", 8);
		const FLinearColor Colour = NameColour(Tag);
		const FVector2f NameSize = Painter.SizeOf(Tag.Name, NameFont);
		const FVector2f StateSize = Tag.State.IsEmpty() ? FVector2f::ZeroVector : Painter.SizeOf(Tag.State, StateFont);
		const float HullHeight = Tag.Hull >= 0.f ? HullBar.Y + 2.f * TagGap : 0.f;
		const float Top = Foot.Y - NameSize.Y - HullHeight - StateSize.Y;

		Painter.Write(Tag.Name, FVector2f(Foot.X - NameSize.X / 2.f, Top), NameFont, Colour);
		if (!Tag.Odds.IsEmpty())
		{
			Painter.Write(Tag.Odds, FVector2f(Foot.X + NameSize.X / 2.f + 3.f * TagGap, Top), FCoreStyle::GetDefaultFontStyle("Bold", 12), FLinearColor(1.f, 0.85f, 0.3f));
		}
		if (Tag.Hull >= 0.f)
		{
			const FVector2f Corner(Foot.X - HullBar.X / 2.f, Top + NameSize.Y + TagGap);
			Painter.Bar(Corner, HullBar, FLinearColor(0.f, 0.f, 0.f, 0.6f));
			Painter.Bar(Corner, FVector2f(HullBar.X * FMath::Min(Tag.Hull, 1.f), HullBar.Y), Colour);
		}
		if (!Tag.State.IsEmpty())
		{
			Painter.Write(Tag.State, FVector2f(Foot.X - StateSize.X / 2.f, Foot.Y - StateSize.Y), StateFont, Colour);
		}
	}

	/** A word that stands just above its place. One with a life rises, and fades in its last third. */
	void DrawNote(const FPainter& Painter, const FBattleNote& Note)
	{
		const TOptional<FVector2f> Foot = Painter.OnWidget(Note.Place);
		if (!Foot) return;
		const float Lived = Note.Seconds > 0.f ? FMath::Clamp(Note.Age / Note.Seconds, 0.f, 1.f) : 0.f;
		const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", 11);
		const FVector2f Size = Painter.SizeOf(Note.Text, Font);
		FLinearColor Colour = SBattleLabels::ColourOf(Note.Tone);
		Colour.A = FMath::Min(1.f, 3.f * (1.f - Lived));
		Painter.Write(Note.Text, *Foot - FVector2f(Size.X / 2.f, Size.Y + NoteRise * Lived), Font, Colour);
	}
}

void SBattleLabels::Construct(const FArguments& InArgs)
{
	Stage = InArgs._Stage;
	Player = InArgs._Player;
	SetVisibility(EVisibility::HitTestInvisible);
}

int32 SBattleLabels::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const ABattleStage* Battle = Stage.Get();
	const ULocalPlayer* Viewer = Player.IsValid() ? Player->GetLocalPlayer() : nullptr;
	// What APlayerController::ProjectWorldLocationToScreen() works out anew for every place is taken once for the frame: the lines have thousands of points.
	FSceneViewProjectionData Projection;
	if (!Battle || !Viewer || !Viewer->ViewportClient || !Viewer->GetProjectionData(Viewer->ViewportClient->Viewport, Projection)) return LayerId;

	const FPainter Painter(Projection, AllottedGeometry, OutDrawElements, LayerId);
	const FBattleShow& Shown = Battle->Shown();
	for (const FGroundLine& Line : Shown.Standing.Lines) DrawLine(Painter, Line);
	for (const FGroundLine& Line : Shown.Plan.Lines) DrawLine(Painter, Line);
	for (const FBlast& Blast : Shown.Blasts) DrawBlast(Painter, Blast);
	for (const FTracer& Tracer : Shown.Tracers) DrawTracer(Painter, Tracer);
	for (const FBattleTag& Label : Shown.Tags)
	{
		const AFigure* Figure = Label.Figure.Get();
		if (!Figure || Figure->IsHidden()) continue;
		if (Label.bChosen) Painter.Circle(BattleGround::OnLand(Figure->GetWorld(), Figure->Place()), ChosenRing, FLinearColor::White, 2.f);
		if (const TOptional<FVector2f> Foot = Painter.OnWidget(Figure->Top())) DrawTag(Painter, Label, *Foot);
	}
	for (const FBattleNote& Word : Shown.Standing.Words) DrawNote(Painter, Word);
	for (const FBattleNote& Word : Shown.Plan.Words) DrawNote(Painter, Word);
	for (const FBattleNote& Note : Shown.Notes) DrawNote(Painter, Note);
	return LayerId + 1;
}

FVector2D SBattleLabels::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D::ZeroVector;
}

FLinearColor SBattleLabels::ColourOf(EBattleTone Tone)
{
	return Tone == EBattleTone::Good ? FLinearColor(0.6f, 1.f, 0.6f) : Tone == EBattleTone::Bad ? FLinearColor(1.f, 0.45f, 0.35f) : FLinearColor::White;
}
