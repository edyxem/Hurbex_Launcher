-- The invitation link (20261230200000_invite_links.sql): Lina sends hers, Marc opens it.
\o /dev/null
select test.join_hurbex(p) from unnest(array['lina', 'marc', 'nino', 'omar']) p;
create table test.links (n int primary key, code text);
insert into test.links values (1, test.did('lina', 'select my_invite_link()'));
create function test.link(which int) returns text language sql stable as $$ select code from test.links where n = which; $$;
create function test.link_call(player text, fn text, which int) returns text language sql as $$
    select test.did(player, format('select %I(%L)', fn, test.link(which)));
$$;

select test.expect('Lina gets a link: 16 random characters', (test.link(1) ~ '^[0-9a-f]{16}$')::text, 'true');
select test.expect('...the same one when she copies it again', test.did('lina', 'select my_invite_link()'), test.link(1));
select test.expect_refused('A stranger with the public key cannot ask whose link it is', test.link_call(null, 'look_invite_link', 1));
select test.expect_refused('Nobody can list the links', test.did('marc', 'select count(*) from invite_links'));
select test.expect_refused('...nor write one', test.did('marc', format('insert into invite_links values (%L, ''0123456789abcdef'', now())', test.id('lina'))));

select test.expect('Marc opens it: he sees who invites him', test.link_call('marc', 'look_invite_link', 1)::jsonb ->> 'name', 'lina');
select test.expect('...Lina is not told', test.sync('lina', '{friends}') || test.sync('lina', '{sent}') || test.sync('lina', '{requests}'), '[][][]');
select test.expect('Marc accepts: friends at once', test.link_call('marc', 'accept_invite_link', 1), 'accepted');
select test.expect('...Lina sees him, come through her link', test.sync('lina', '{friends,0,name}') || test.sync('lina', '{friends,0,by_link}'), 'marctrue');
select test.expect('...for Marc it is not his link', test.sync('marc', '{friends,0,by_link}'), 'false');
select test.expect('Accepting twice changes nothing', test.link_call('marc', 'accept_invite_link', 1), 'already');
select test.expect('Opened again: already friends', test.link_call('marc', 'look_invite_link', 1)::jsonb ->> 'state', 'friends');
select test.expect('Lina opens her own link', test.link_call('lina', 'look_invite_link', 1)::jsonb ->> 'state', 'yourself');
select test.expect('...and cannot be her own friend', test.link_call('lina', 'accept_invite_link', 1), 'yourself');

select test.did('nino', $$select ask_friend('lina')$$);
select test.expect('Nino had already asked her: the link says yes', test.link_call('nino', 'accept_invite_link', 1), 'accepted');
select test.expect('...one friendship, no request left', test.did('lina', $$select (sync_friends() -> 'requests')::text || jsonb_array_length(sync_friends() -> 'friends')$$), '[]2');
select test.expect('A made-up code', test.did('omar', $$select look_invite_link('0123456789abcdef')$$), '{"state": "unknown"}');

update invite_links set expires_at = now() - interval '1 minute';
select test.expect('Too old: nobody behind it', test.link_call('omar', 'look_invite_link', 1), '{"state": "unknown"}');
select test.expect('...and nothing to accept', test.link_call('omar', 'accept_invite_link', 1), 'unknown');
insert into test.links values (2, test.did('lina', 'select my_invite_link()'));
select test.expect('Copied after that: a new link', (test.link(2) <> test.link(1))::text, 'true');
select test.did('lina', 'select stop_invite_link()');
select test.expect('Stopped by Lina: it no longer works', test.link_call('omar', 'accept_invite_link', 2), 'unknown');

insert into test.links values (3, test.did('lina', 'select my_invite_link()'));
select test.did('lina', format('select end_friendship(%L)', test.id('marc')));
select test.expect('Lina removes Marc: he cannot come back with her link', test.link_call('marc', 'accept_invite_link', 3), 'unknown');
insert into test.links values (4, test.did('lina', 'select my_invite_link()'));
select test.did('omar', $$select ask_friend('lina')$$);
select test.did('lina', format('select end_friendship(%L)', test.id('omar')));
select test.expect('Declining a request leaves the link alone', test.link_call('omar', 'look_invite_link', 4)::jsonb ->> 'state', 'open');

insert into auth.users (email) values ('noname@test.invalid');
insert into test.players select 'noname', id from auth.users where email = 'noname@test.invalid';
select test.expect('Without a Hurbex name: no link', test.did('noname', 'select my_invite_link()'), null);
select test.expect('...and no friend yet', test.link_call('noname', 'accept_invite_link', 4), 'unknown');
\o
