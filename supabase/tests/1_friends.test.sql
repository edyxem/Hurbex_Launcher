-- Two players become friends and talk; a third one, who knows neither, tries to get in the way.
\o /dev/null
select test.join_hurbex(p) from unnest(array['alice', 'bruno', 'eve']) p;

-- ---- Friend request ----
select test.expect('Alice finds Bruno by his exact name', test.did('alice', $$select username from find_player(' Bruno ')$$), 'bruno');
select test.expect('...but not with a part of it', test.did('alice', $$select count(*) from find_player('bru')$$), '0');
select test.expect('Before the request, Alice cannot read his profile', test.did('alice', $$select count(*) from profiles where username = 'bruno'$$), '0');
select test.expect('Alice asks Bruno', test.did('alice', $$select ask_friend('Bruno')$$), 'asked');
select test.expect('...twice: still one request', test.did('alice', $$select ask_friend('bruno')$$), 'asked');
select test.expect('...not herself', test.did('alice', $$select ask_friend('alice')$$), 'yourself');
select test.expect('...nor somebody who does not exist', test.did('alice', $$select ask_friend('nobody')$$), 'unknown');
select test.expect_refused('Nobody makes a friendship by hand', test.did('eve', format('insert into friendships (requester, addressee, status) values (%L, %L, ''accepted'')', test.id('eve'), test.id('bruno'))));
select test.expect('Bruno sees the request, with her name', test.did('bruno', $$select p.username from friendships f join profiles p on p.id = f.requester where f.status = 'pending'$$), 'alice');
select test.expect('Eve sees nothing of it', test.did('eve', 'select count(*) from friendships'), '0');
select test.expect_refused('Alice cannot accept in his place', test.did('alice', $$update friendships set status = 'accepted'$$));
select test.expect_refused('No message before he accepts', test.did('alice', format('insert into messages (sender, recipient, body) values (%L, %L, ''hi'')', test.id('alice'), test.id('bruno'))));

-- ---- "Et vice versa": Bruno adds Alice too, instead of accepting ----
select test.expect('Bruno adds Alice too: they are friends at once', test.did('bruno', $$select ask_friend('alice')$$), 'accepted');
select test.expect('Both added each other: one friendship, no request left behind', (select string_agg(status, ', ' order by status) from friendships), 'accepted');

-- ---- Chat ----
select test.expect('Alice writes to Bruno', test.did('alice', format('insert into messages (sender, recipient, body) values (%L, %L, ''On joue ce soir ?'')', test.id('alice'), test.id('bruno'))), '1 rows');
select test.expect('Bruno reads it', test.did('bruno', 'select body from messages order by id desc limit 1'), 'On joue ce soir ?');
select test.expect('Bruno answers', test.did('bruno', format('insert into messages (sender, recipient, body) values (%L, %L, ''Oui, 21 h ! 🎮'')', test.id('bruno'), test.id('alice'))), '1 rows');
select test.expect('Alice reads the answer', test.did('alice', 'select body from messages order by id desc limit 1'), 'Oui, 21 h ! 🎮');
select test.expect('Eve reads nothing', test.did('eve', 'select count(*) from messages'), '0');
select test.expect_refused('A stranger without an account reads nothing', test.did(null, 'select count(*) from messages'));
select test.expect_refused('Eve cannot write to Bruno', test.did('eve', format('insert into messages (sender, recipient, body) values (%L, %L, ''spam'')', test.id('eve'), test.id('bruno'))));
select test.expect_refused('Eve cannot write in the name of Alice', test.did('eve', format('insert into messages (sender, recipient, body) values (%L, %L, ''fake'')', test.id('alice'), test.id('bruno'))));
select test.expect_refused('An empty message is refused', test.did('alice', format('insert into messages (sender, recipient, body) values (%L, %L, ''   '')', test.id('alice'), test.id('bruno'))));
select test.expect_refused('A message cannot be dated by its sender', test.did('alice', format('insert into messages (sender, recipient, body, created_at) values (%L, %L, ''late'', ''2030-01-01'')', test.id('alice'), test.id('bruno'))));
select test.expect_refused('Nobody rewrites a message', test.did('bruno', $$update messages set body = 'changed'$$));

select test.did('bruno', format('insert into chat_reads values (%L, %L, 1)', test.id('bruno'), test.id('alice')));
select test.expect('Alice does not see how far Bruno has read', test.did('alice', 'select count(*) from chat_reads'), '0');

-- ---- What they play ----
select test.did('alice', format('insert into presence (user_id, game_name, since) values (%L, ''Iron Vale'', now())', test.id('alice')));
select test.expect('Bruno sees what Alice plays', test.did('bruno', 'select game_name from presence'), 'Iron Vale');
select test.expect('Eve does not', test.did('eve', 'select count(*) from presence'), '0');
select test.did('alice', 'update profiles set share_playing = false where id = auth.uid()');
select test.expect('Alice stops sharing: Bruno sees her online, without a game', test.did('bruno', $$select coalesce(game_name, 'none') from presence$$), 'none');
select test.did('alice', $$update presence set game_name = 'Iron Vale'$$);
select test.expect('...even if a game is sent all the same', test.did('bruno', $$select coalesce(game_name, 'none') from presence$$), 'none');

-- ---- Invitation, planned game ----
select test.expect('Alice invites Bruno', test.did('alice', format('insert into invites (sender, recipient, game_name) values (%L, %L, ''Iron Vale'')', test.id('alice'), test.id('bruno'))), '1 rows');
select test.expect_refused('Alice cannot answer in his place', test.did('alice', $$update invites set answer = 'join'$$));
select test.expect_refused('Nor send an invitation already accepted', test.did('alice', format('insert into invites (sender, recipient, game_name, answer) values (%L, %L, ''Iron Vale'', ''join'')', test.id('alice'), test.id('bruno'))));
select test.expect('Bruno accepts', test.did('bruno', $$update invites set answer = 'join' where answer is null$$), '1 rows');
select test.expect('Alice sees his answer', test.did('alice', 'select answer from invites order by id limit 1'), 'join');
select test.expect('Alice plans a game with him', test.did('alice', format('insert into plans (owner, friend, game_name, starts_at) values (%L, %L, ''Iron Vale'', now() + interval ''1 day'')', test.id('alice'), test.id('bruno'))), '1 rows');
select test.expect('Bruno sees it', test.did('bruno', 'select game_name from plans'), 'Iron Vale');

-- ---- Accepting and refusing with the buttons ----
select test.did('eve', $$select ask_friend('alice')$$);
select test.expect('Alice refuses Eve', test.did('alice', format('delete from friendships where requester = %L', test.id('eve'))), '1 rows');
select test.did('eve', $$select ask_friend('alice')$$);
select test.expect('Eve asks again, Alice accepts', test.did('alice', $$update friendships set status = 'accepted' where addressee = auth.uid() and status = 'pending'$$), '1 rows');
select test.expect('Eve still sees nothing between Alice and Bruno', test.did('eve', 'select count(*) from messages'), '0');

-- ---- The end of a friendship ----
select test.expect('Bruno removes Alice', test.did('bruno', format('delete from friendships where %L in (requester, addressee)', test.id('alice'))), '1 rows');
select test.expect_refused('Then she cannot write to him any more', test.did('alice', format('insert into messages (sender, recipient, body) values (%L, %L, ''hello?'')', test.id('alice'), test.id('bruno'))));
\o
