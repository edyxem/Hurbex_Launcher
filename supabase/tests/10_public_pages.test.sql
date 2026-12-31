-- The public page of a player (20261230110000_public_pages.sql). Name of a file: run in the order of
-- the names, "10_" comes before "1_friends": it needs the helpers only.
\o /dev/null
select test.join_hurbex('xena'); select test.join_hurbex('yuri');
create table test.pages (n int primary key, code text);
create function test.page(n int) returns text language sql as $$ select code from test.pages p where p.n = page.n; $$;
create function test.see(viewer text, n int) returns text language sql as $$
    select test.did(viewer, format('select see_public_page(%L)', test.page(n)));
$$;
select test.expect('No page at the start', test.did('xena', $$select sync_friends() ->> 'page'$$), null);
insert into test.pages values (1, test.did('xena', 'select set_public_page(true)'));
select test.expect('Turned on: a code of 16 characters', (test.page(1) ~ '^[0-9a-f]{16}$')::text, 'true');
select test.expect('...the same when asked again', test.did('xena', 'select set_public_page(true)'), test.page(1));
select test.expect('...and Hurbex is told', test.did('xena', $$select sync_friends() ->> 'page'$$), test.page(1));
select test.expect('A stranger sees the name, nothing else', test.see(null, 1), '{"name": "xena", "games": null, "figures": null}');

select test.did('xena', 'select set_shown(true, true)');
select test.did('xena', $$select set_library(E'Ember Rift\nIron Vale')$$);
select test.did('xena', 'select set_figures(7, 120, 4)');
select test.expect('Public library and figures: on the page', test.see(null, 1),
    '{"name": "xena", "games": "Ember Rift\nIron Vale", "figures": {"hours": 120, "level": 7, "badges": 4}}');
select test.expect('...for somebody signed in too', test.see('yuri', 1), test.see(null, 1));
select test.did('xena', 'select set_shown(false, true)');
select test.expect('The library private again: gone from the page', test.see(null, 1)::jsonb ->> 'games', null);
select test.expect('...the figures stay', test.see(null, 1)::jsonb #>> '{figures,level}', '7');

select test.expect('A made-up code: nobody', test.did(null, $$select see_public_page('0123456789abcdef')$$), null);
select test.expect('No code: nobody', test.did(null, 'select see_public_page(null)'), null);
select test.expect_refused('A stranger cannot list the pages', test.did(null, 'select count(*) from public_pages'));
select test.expect('Another player sees no page in the table', test.did('yuri', 'select count(*) from public_pages'), '0');
select test.expect_refused('...nor turns one on for somebody', test.did('yuri', format('insert into public_pages values (%L, ''0123456789abcdef'')', test.id('xena'))));
select test.expect_refused('Nobody chooses their own code', test.did('xena', 'update public_pages set code = ''0000000000000000'' where owner = auth.uid()'));
select test.expect_refused('A stranger has no page', test.did(null, 'select set_public_page(true)'));
select test.did('yuri', 'select set_public_page(false)');
select test.expect('Yuri turns his off: hers stays', test.see(null, 1)::jsonb ->> 'name', 'xena');

select test.expect('Turned off', test.did('xena', 'select set_public_page(false)'), null);
select test.expect('...the link shows nobody', test.see(null, 1), null);
insert into test.pages values (2, test.did('xena', 'select set_public_page(true)'));
select test.expect('Turned on again: another link', (test.page(2) <> test.page(1))::text, 'true');
select test.did('xena', 'select delete_account()');
select test.expect('Account deleted: the page is gone', test.see(null, 2), null);
\o
