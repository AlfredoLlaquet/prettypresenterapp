# Listening history

Pretty Music Presenter™ starts a history entry when the player you’re following reports that a song is playing. The app keeps the entry even if you skip the song a second later. Pausing and resuming a song continues the same entry.

## Find a song

Open **Listening history**. The newest listens appear first. **Older** and **Newer** move through 100 entries at a time. Drag a column heading to move the column, or drag its edge to change its width.

Enter any combination of words from the title, artist, album, genre, country and release year. For example, enter *Spain rock 1982* to find recordings whose details include all three terms. The search ignores capitalization. A recording can appear in the results as soon as the app learns a missing detail.

To find out what you heard last Saturday, check **From** and set both dates to last Saturday. The dates refer to the start of each listen in your current time zone. **Year** in the table is the recording’s release year.

Select a row to see the totals for that recording across your entire history. Double-click the row or choose **Show song details** to inspect the recording. **Clear filters** returns to the complete list.

## What counts as a play

The play threshold is the minimum time a recording must play before it contributes to the play count. Set the threshold to zero to count every listen. A change applies to the whole history, so you can change your mind without losing any entries. Use **Counted plays** or **Below the play threshold** to see how the setting affects individual listens.

- **Time heard** shows the time the player reported playing, in hours, minutes and seconds. Pauses add no time. Skipping ahead by two minutes doesn’t add two minutes.
- **First play** and **Last play** use the start times of listens that met the threshold. For the recording playing now, **Previous play** excludes the current listen.
- **Time with this artist** includes short listens, even those below the threshold.
- **Rank** compares the recording’s play count with the counts for other recordings by the same artist. Two recordings with the same count share a rank.

The app matches recordings by the artist, title and album the player supplies. Two albums with the same song get separate counts. Different versions with identical credits can share a count. Without an artist credit, the app leaves out the artist’s totals and rank.

The app can recognize a repeat when the player reports the position advancing from the end of the song to the beginning. A player that omits its position can make repeated plays look like one long listen. The app can only count music it observes while running.

## How the app saves history

The listening history stays in the local SQLite database. The app saves the start of a listen immediately and updates the elapsed time about every five seconds, when playback pauses, when the track changes and on a normal exit. If the computer loses power, the most recent few seconds can be missing. If the database is temporarily busy, the app keeps pending play records in memory and retries while running.

[The history component](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/src/history.cpp) keeps the player and start time for each listen in `history_play`, the recording’s credits and searchable details in `history_recording`, and the artist’s country in `history_artist`. Timestamps use milliseconds since January 1, 1970, at midnight UTC. A separate clock measures elapsed time. The app allows a brief interruption in player reports and limits the time it credits after an unusually long gap.

[The history test](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/tests/history_test.cpp) uses a temporary database and a simulated clock. It exercises pauses, seeks, repeats, late album credits, changes to the threshold, reopening the database, and the search and navigation controls in the history window. Its CTest name is `history`.
