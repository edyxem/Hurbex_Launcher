-- A group of players talks and plans a game. Chloe creates it; David and Emma come with her;
-- Fatou joins later; Gus stays outside.
\o /dev/null
select test.join_hurbex(p) from unnest(array['chloe', 'david', 'emma', 'fatou', 'gus']) p;
create function test.befriend(a text, b text) returns void language sql as $$
    select test.did(a, format('select ask_friend(%L)', b)); select test.did(b, format('select ask_friend(%L)', a));
$$;
select test.befriend('chloe', 'david'), test.befriend('chloe', 'emma'), test.befriend('chloe', 'gus'), test.befriend('david', 'fatou');
create function test.the_group() returns uuid language sql stable as $$ select id from public.groups where name = 'Les nocturnes'; $$;
create function test.says(player text, words text) returns text language sql as $$
    select test.did(player, format('insert into group_messages (group_id, sender, body) values (%L, %L, %L)', test.the_group(), test.id(player), words));
$$;
create function test.create_with(player text, title text, friends text[]) returns text language sql as $$
    select test.did(player, format('select create_group(%L, %L)', title, (select array_agg(test.id(f)) from unnest(friends) f)));
$$;

-- ---- Creating ----
select test.expect('One friend is not a group', test.create_with('chloe', 'Duo', array['david']), 'refused: group_too_small');
select test.expect('The same friend twice counts once', test.create_with('chloe', 'Duo', array['david', 'david']), 'refused: group_too_small');
select test.expect('Somebody who is not a friend does not count', test.create_with('chloe', 'Trio', array['david', 'fatou']), 'refused: group_too_small');
select test.expect('A group needs a name', test.create_with('chloe', '   ', array['david', 'emma']), 'refused: group_name_missing');
select test.expect('A name of 31 letters is too long', test.create_with('chloe', repeat('é', 31), array['david', 'emma']), 'refused: group_name_too_long');
select test.create_with('chloe', ' Les nocturnes ', array['david', 'emma']);
select test.expect('Chloe creates "Les nocturnes": three people', (select count(*)::text from group_members where group_id = test.the_group()), '3');
select test.expect('Emma sees the group', test.did('emma', 'select name from groups'), 'Les nocturnes');
select test.expect('Emma and David are not friends, but read each other''s name', test.did('emma', $$select username from profiles where username = 'david'$$), 'david');
select test.expect('Gus, a friend of Chloe, does not see the group', test.did('gus', 'select count(*) from groups'), '0');

-- ---- Talking ----
select test.expect('Chloe writes', test.says('chloe', 'Quelqu''un ce soir ?'), '1 rows');
select test.expect('David answers', test.says('david', 'Moi, après 21 h'), '1 rows');
select test.expect('Emma reads both, in order', test.did('emma', $$select string_agg(body, ' / ' order by id) from group_messages$$), 'Quelqu''un ce soir ? / Moi, après 21 h');
select test.expect('Gus reads nothing', test.did('gus', 'select count(*) from group_messages'), '0');
select test.expect_refused('Gus cannot write in it', test.says('gus', 'Laissez-moi entrer'));
select test.expect_refused('David cannot write in the name of Emma', test.did('david', format('insert into group_messages (group_id, sender, body) values (%L, %L, ''fake'')', test.the_group(), test.id('emma'))));
select test.expect_refused('An empty message is refused', test.says('chloe', '  '));
select test.expect_refused('Nobody rewrites a message', test.did('david', $$update group_messages set body = 'x'$$));

-- ---- Inviting everybody, planning ----
select test.expect('Chloe invites the group to play', test.did('chloe', format('insert into group_messages (group_id, sender, game_name) values (%L, %L, ''Iron Vale'')', test.the_group(), test.id('chloe'))), '1 rows');
create function test.answers(player text, as_player text, what text) returns text language sql as $$
    select test.did(player, format('insert into group_answers select id, %L, %L from group_messages where game_name is not null on conflict (message_id, user_id) do update set answer = excluded.answer', test.id(as_player), what));
$$;
select test.expect('David says yes', test.answers('david', 'david', 'join'), '1 rows');
select test.expect('Emma says later', test.answers('emma', 'emma', 'later'), '1 rows');
select test.expect('...then yes', test.answers('emma', 'emma', 'join'), '1 rows');
select test.expect_refused('Emma cannot answer for Chloe', test.answers('emma', 'chloe', 'no'));
select test.expect('Chloe counts two yes', test.did('chloe', $$select count(*) from group_answers where answer = 'join'$$), '2');
select test.expect_refused('Nobody answers a message that is not an invitation', test.did('david', format('insert into group_answers select min(id), %L, ''join'' from group_messages', test.id('david'))));
select test.expect('David plans a game for the group', test.did('david', format('insert into group_plans values (%L, %L, ''Iron Vale'', now() + interval ''1 day'')', test.the_group(), test.id('david'))), '1 rows');
select test.expect('Emma sees it', test.did('emma', 'select game_name from group_plans'), 'Iron Vale');
select test.expect('Gus does not', test.did('gus', 'select count(*) from group_plans'), '0');

-- ---- Joining later ----
select test.expect_refused('Gus cannot add himself', test.did('gus', format('select add_to_group(%L, %L)', test.the_group(), test.id('gus'))));
select test.expect_refused('Nor enter by hand', test.did('gus', format('insert into group_members (group_id, user_id) values (%L, %L)', test.the_group(), test.id('gus'))));
select test.expect_refused('Emma cannot add Fatou, whom she does not know', test.did('emma', format('select add_to_group(%L, %L)', test.the_group(), test.id('fatou'))));
select test.did('david', format('select add_to_group(%L, %L)', test.the_group(), test.id('fatou')));
select test.expect('David adds Fatou, his friend', test.did('fatou', 'select count(*) from group_members'), '4');
select test.expect('Fatou does not read what was said before she came', test.did('fatou', 'select count(*) from group_messages'), '0');
select test.says('emma', 'Bienvenue !');
select test.expect('...but reads what follows', test.did('fatou', 'select body from group_messages'), 'Bienvenue !');

-- ---- Leaving ----
select test.did('emma', format('select leave_group(%L)', test.the_group()));
select test.expect('Emma leaves: she reads nothing more', test.did('emma', 'select count(*) from group_messages'), '0');
select test.expect_refused('...and cannot write', test.says('emma', 'encore moi'));
select test.expect('The others keep the group', test.did('chloe', 'select count(*) from group_members'), '3');
delete from auth.users where id = test.id('david');
select test.expect('David deletes his account: his messages go with him', test.did('chloe', $$select count(*) from group_messages where body like 'Moi%'$$), '0');
select test.did('chloe', format('select leave_group(%L)', test.the_group()));
select test.did('fatou', format('select leave_group(%L)', test.the_group()));
select test.expect('The last one leaves: the group and its messages are gone', (select (select count(*) from groups) || ' ' || (select count(*) from group_messages)), '0 0');

-- ---- Twenty people at most ----
select test.join_hurbex('many' || i) from generate_series(1, 20) i;
select test.did('many' || i, 'select ask_friend(''chloe'')') from generate_series(1, 20) i; -- they ask, she accepts: she does not reach her own limit (test 9)
select test.did('chloe', format('select accept_friend(%L)', test.id('many' || i))) from generate_series(1, 20) i;
select test.expect('21 people: refused', test.create_with('chloe', 'Trop', (select array_agg('many' || i) from generate_series(1, 20) i)), 'refused: group_too_big');
select test.create_with('chloe', 'Les nocturnes', (select array_agg('many' || i) from generate_series(1, 19) i));
select test.expect('20 people: accepted', (select count(*)::text from group_members where group_id = test.the_group()), '20');
select test.expect('...and nobody more', test.did('chloe', format('select add_to_group(%L, %L)', test.the_group(), test.id('many20'))), 'refused: group_too_big');

-- ---- Every table is protected ----
select test.expect('Every online table has Row Level Security', (select string_agg(relname, ', ') from pg_class where relnamespace = 'public'::regnamespace and relkind = 'r' and not relrowsecurity), null);
select test.expect('A stranger without an account can open no table', (select string_agg(distinct table_name, ', ') from information_schema.role_table_grants where table_schema = 'public' and grantee in ('anon', 'PUBLIC')), null);
\o
