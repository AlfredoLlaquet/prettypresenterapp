# The music encyclopedia

When a song starts, Pretty Music Presenter™ shows what the player supplied and what the app already knows. It can look up the rest while you listen. MusicBrainz and AI lookups start switched off. You can listen, keep a history and edit the encyclopedia without an account.

The app keeps separate entries for an artist, an album and a recording. Suppose you play three songs from one album. A biography you saved during the first song appears during the other two. You can correct the genre of just the third song.

## Choose where to look

Open the encyclopedia tab in **Settings**. Choose one or both options, then click **Save encyclopedia settings**. Saving cancels outstanding lookups. The app uses the new settings for subsequent songs. Use the panel’s refresh command to look up the current recording immediately.

- **Look up recordings and artists on MusicBrainz** uses the [MusicBrainz catalog](https://musicbrainz.org/). A matching recording can supply the year of its first release. If the album also matches, the app can obtain its release year and a [Cover Art Archive](https://coverartarchive.org/) address. The artist’s entry can supply the country, year the group formed, genre and a link to a Wikimedia Commons picture.
- **Optional AI lookups** can supply missing facts, a short biography and the names of related artists. When both services are enabled, the app checks MusicBrainz first. AI providers can make mistakes, particularly with obscure recordings or artists who share a name.

MusicBrainz receives the artist and title. An AI provider also receives the album name. The app sends neither audio nor listening statistics to these services. It skips online lookups if the player omits the artist or title. A picture address may point to a separate website.

### Connect an AI provider

Choose a provider. Check the **Model** field against the models available to your account. Paste an API key from the provider into **API key**, or have the program that launches the app supply the key in the environment variable listed below.

| Provider | API documentation | Environment variable |
| --- | --- | --- |
| OpenAI | [Responses](https://developers.openai.com/api/docs/guides/text) | `OPENAI_API_KEY` |
| Anthropic | [Messages](https://platform.claude.com/docs/en/build-with-claude/working-with-messages) | `ANTHROPIC_API_KEY` |
| Google | [Gemini](https://ai.google.dev/api/generate-content) | `GEMINI_API_KEY` |

A pasted key stays in memory for the current session. Changing providers and saving the settings discards that key. The app never saves the key to its settings, encyclopedia or activity log. If you set an environment variable, restart the app from an environment that includes it.

To use a model on your computer, start a server that accepts OpenAI-compatible chat completions. Select **Local server**, enter the model name your server recognizes and set **Local server port**. The app sends requests to `http://127.0.0.1:11434/v1/chat/completions` by default. It sends no API key. Check your server’s configuration if you need all processing to stay on your computer.

### Limit requests and check progress

Providers may charge for API use. **Daily request limit** starts at ten and counts attempts across all AI providers on this computer under your account, including local requests and manual refreshes. The counter resets at local midnight. Set the limit to zero to stop AI requests. To cap the amount you spend in dollars, use the billing controls your provider offers. The price of individual requests can vary.

The bottom of the encyclopedia tab shows the current operation, today’s AI request count and the number of tracks waiting. **Copy activity log** copies up to 250 recent messages from this session. **Cancel pending lookups** clears the queue and stops waiting for a response. A service may still process and charge for a request it has already received. New songs can start new lookups.

## Correct an entry

Open **Edit music information** for the recording you want to change. Editing a field checks **Keep** beside it. Click **Save** to protect that value from future lookups. You can even keep a field blank. To show the automatically obtained value again, clear **Keep** and save.

Enter a four-digit year. For a picture, supply an HTTPS address that points to the image. Fields for an unidentified artist or album stay out of the editor. When a track has no genre of its own, the panel can display the artist’s genre.

A manual refresh can replace automatic values, including ones from an earlier provider. It leaves checked fields alone. If the app already knows everything you want to keep, you can turn off both services without losing the saved information.

## Matching and recovery

The app matches the artist, album and title after trimming surrounding whitespace and normalizing Unicode. Capitalization matters. A spelling change can create another entry. Two artists with exactly the same credited name may share information. The MusicBrainz search compares the title, artist credit and, where available, duration. It prefers a match on the album and skips ambiguous credits involving several artists.

Successful lookups survive a restart. If MusicBrainz has no matching recording, the next automatic search for it can run after a week. After a connection failure, the app can check again on a later play after ten minutes. Manual refresh bypasses these waiting periods.

Before sending an AI request, the app saves the attempt and the requested entries in the same SQLite transaction. If a reply never arrives, the app keeps the previous values and avoids automatically paying for a second attempt. Use the refresh command to retry. If the provider rejects the key, model or request rate, check the activity log, correct the settings or wait for the provider’s quota to reset, then save the settings to resume.

## Implementation and tests

The app shares its SQLite connection with listening history. The `catalog_entries` table keeps downloaded facts and manual edits in separate columns. The `catalog_usage` table counts daily AI requests. The [encyclopedia implementation](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/src/encyclopedia.cpp) reads the latest edits again before committing a network reply. It spaces MusicBrainz requests at least 1.1 seconds apart and identifies the application in the request header.

The [encyclopedia test](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/tests/encyclopedia_test.cpp) uses a temporary database and simulated replies for all five services, including the local server. It exercises matching, credential handling, protected corrections, usage limits and recovery across restarts. It makes no requests to external services.
