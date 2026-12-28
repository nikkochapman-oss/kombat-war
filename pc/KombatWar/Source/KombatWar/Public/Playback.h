#pragma once

#include "CoreMinimal.h"
#include "Kombat/Orders.h"

class ABattleStage;
class FBattleSession;

/**
 * Shows what the rules say has happened, one thing after another, so that the player can follow it: somebody walks, a round flies,
 * a word rises over a figure. The rules are ahead of the picture while it plays. What the player's side cannot see is left out here.
 */
class KOMBATWAR_API FPlayback
{
public:
	FPlayback();
	~FPlayback();
	FPlayback(const FPlayback&) = delete;
	FPlayback& operator=(const FPlayback&) = delete;

	/** Puts the events of an outcome behind what is already waiting. Call it straight after the order or step that gave the outcome: the session must still be as that left it. */
	void Queue(const FBattleSession& Session, const kombat::Outcome& Outcome);
	/** Puts a pause behind what is waiting, in seconds at the usual pace. */
	void QueueWait(float Seconds);

	/** Plays on for so many seconds of the clock, on the figures of the stage. */
	void Tick(ABattleStage& Stage, float Seconds);
	/** Is something being played, or waiting to be? */
	bool IsPlaying() const;

	/** Drops everything that waits, and writes its lines into the log. The stage brings the picture in line with the battle afterwards. */
	void Skip();
	/** Three times the usual pace, or the usual one. */
	void SetFast(bool bFast);
	bool IsFast() const { return bIsFast; }

private:
	struct FClips; // what is shown, one thing after another: a walk, a round in the air, a word, a wait

	TUniquePtr<FClips> Clips;
	bool bIsFast = false;
};
