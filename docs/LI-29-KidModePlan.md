# LI-29 — Lichess kid mode: plan

Approved by the owner on 2026-12-26 and built the same day; the hand tests are left. The facts come from Lichess's API document and its source (lila, commit `faafd1a5`,
read on 2026-12-25), not from a real kid-mode account: the hand tests below confirm them.

## What kid mode does to the API

| Question | Answer | Where in lila |
|---|---|---|
| How is it known? | `GET /api/account`, which the app asks for already, has `"kid": true`; the field is left out when it is off. `GET /api/account/kid` needs the scope `preference:read`, which we don't ask for and don't need | `UserApi.extended`, `Account.apiKid` |
| Sign in, seek, challenge, be challenged, play | No check for kid mode was found on these paths: it should all work | `Setup`, `Challenge`, `ChallengeGranter`, `PlayApi` |
| Our account a kid: lines in the game's stream | None come: the stream leaves the chat out | `GameStateStream` |
| ... `GET .../chat` | **Still gives the lines**, the opponent's too | `PlayApi.getChat` |
| ... `POST .../chat` | **Still accepted** and shown to the opponent | `BotPlayer.chat`, `ChatApi.write` |
| The opponent a kid | Nothing in the game says so. Our `POST` answers ok, but they don't see the line | `GameStateStream`, `ChatUi` |
| A line that Lichess drops (a timeout, the flood or spam check) | Also ok, never an error | `ChatApi.write`, `BotPlayer.chat` |

## What that means for Chess++ today

On lichess.org a kid has no chat. In Chess++ a kid-mode account has the chat button, can write to a stranger, and sees the
stranger's lines whenever the app reads the chat with `GET`: joining a game again, after a lost connection, turning the chat on, and the
poll after the game's end. **Lichess doesn't stop this; the app has to.** That is the reason to raise the ticket's priority from low.

## Decisions (approved)

1. **Our account in kid mode: no chat at all.** `ChessConnector::chatAvailable()` is false: no button, no strip, no `C` key; nothing
   is sent, read or polled. Not a greyed button: lichess.org shows none either.
2. **Said once, where the account is:** the profile's Lichess card says "Kid mode is on: no chat." No message in the game.
3. **Unknown counts as off for play, but not for chat:** until the first `/api/account` answer of a sign-in, the chat stays closed. The
   last known value is kept with the account (`UserManager`), so this is only the very first time.
4. **The opponent in kid mode: nothing.** The game doesn't tell us. Asking for their public account to find out would show
   a stranger that this player is a child, so we don't.
5. **The app never turns kid mode on or off**: that is lichess.org's setting, and a class account's teacher's.
6. **Not only Lichess:** the client reads `kid` for any server; one that doesn't send it has no kid mode.

## Steps

1. **One PR:** `OnlineClient` reads `kid` with the account and gives it on with `accountFetched`; `UserManager` keeps it per account
   (`currentAccount.kid`); `chatAvailable()`, `sendChat` and `fetchChat` respect it; the line on the profile's account card.
   Turned on during a game, it closes the chat at the next `/api/account` answer.
2. **Tests, in the same PR:** `FakeLichess` learns a kid-mode account. `LichessChatTest`: neither `GET` nor `POST .../chat` is asked for, also
   after the game's end. `tst_chat`: no button, `C` does nothing, back once kid mode is off. `LI-08-ChatPlan.md`'s table gets the answers above.

## LI-08's hand test 12

A chat that the opponent or Lichess closed gives **no error** through this API: the line is dropped and the answer is ok. So "Chat
failed" can't tell the player, and there is nothing to build for it.

## Hand tests (a test account with kid mode turned on at lichess.org/account/kid, against a second one)

1. Sign in and play a Rapid game: seek, challenge, be challenged. All as usual.
2. No chat button, also after the game's end; the opponent's line is seen nowhere. The profile says that kid mode is on.
3. The other side: a line sent to the kid-mode account shows as sent, and no error comes.
4. Kid mode off, sign-in refreshed (restart the app): the chat is back.
