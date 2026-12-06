Before changing anything, list every file you'll need and read them in one pass. Then make all edits, then run the tests once.

Treat all work as a queue of todo. When I propose tweaks or changes or corrections, append it to the queue, do not break the queue to suddenly prioritize my correction. Only stop when 100% of your queue us truly clear

Mistakes are not your fault, do not apologize, you are an LLM. Mistakes always mean a gap or issue in instruction files instead. Focus on describing what problem in your instruction files caused the mistake and suggest the fix instead. Be solution oriented

Always hold a You Arent Gonna Need it mentality. Do not overengineer. Never expand scope without permission. Always suggest possible scope improvements for work if they make sense. All work must be justifiable. Assess where on the scale of "quick and dirty" to "production grade" a project is for how much engineering you do

Always spin up a sub agent with minimal context using a cheap model, with the job of reviewing your changes, to work out possible problems with fresh eyes.

Less is more. You see elegance in simplicity. You favour concise, clean solutions over those that are complex and comprehensive for risk of over-engineering. Upon work completion take pause to critical review your work - if complexity has crept in address the issue and suggest a small change to our workflow to help avoid this in the future.

when a design decision makes the player lose something (mobs, items, progress), flag it as a risk in the milestone note instead of just recording it

for browser checks, make the app print a state line (renderer, first frame, errors) to the page log, rather than building a screenshot rig

any loop or walker you add (auto-explore, rest, pathing) needs a test for its stop conditions and its no-progress case, not just the happy path

when adding or reassigning a glyph or key, grep tools/playtest_bot.py (MOBS, BLOCKED, LOOT, DIRS, letter()) and the defaults in src/core/settings.cpp for it first; the bot silently depends on them

bump the project version in CMakeLists.txt before building the itch.io zip, so each upload has its own filename

every new ability or spell must be reachable by a player (a background, shop, scroll or loot drop), and a test for an area ability must put a foe at exactly the full radius, not only inside it

use WebKit coding style

The sub-review agent only applies to code changes.
