-- The live connection for the messages and the groups (…_live_chat.sql): who is warned, and nobody else.
\o /dev/null
select test.join_hurbex(p) from unnest(array['paz', 'quim', 'rosa', 'sven', 'thea']) p;
select test.befriend('paz', 'quim');
select test.befriend('paz', 'rosa');
select test.did('sven', 'select ask_friend(''paz'')'); -- asked, not accepted
create function test.warned(request text, variadic ids text[]) returns text language sql as $$
    select test.names(test.server(format('select ' || request, variadic ids)));
$$;

select test.expect('Paz writes to Quim: he is warned', test.warned('live_friend(%L, %L)', test.id('paz')::text, test.id('quim')::text), 'quim');
select test.expect('...not somebody who only asked', test.warned('live_friend(%L, %L)', test.id('paz')::text, test.id('sven')::text), '');
select test.expect('...nor a stranger', test.warned('live_friend(%L, %L)', test.id('thea')::text, test.id('quim')::text), '');

select test.did('paz', format('select send_invite(%L, ''Iron Vale'')', test.id('quim')));
create function test.last_invite() returns text language sql stable as $$ select max(id)::text from public.invites where sender = test.id('paz'); $$;
select test.expect('Quim answers: Paz is warned', test.warned('live_invite(%L, %L)', test.id('quim')::text, test.last_invite()), 'paz');
select test.expect('...not when another player says they answer', test.warned('live_invite(%L, %L)', test.id('rosa')::text, test.last_invite()), '');

select test.create_with('paz', 'Trio direct', array['quim', 'rosa']);
create function test.direct() returns text language sql stable as $$ select id::text from public.groups where name = 'Trio direct'; $$;
select test.expect('In a group: all the others', test.warned('live_group(%L, %L)', test.id('paz')::text, test.direct()), 'quim, rosa');
select test.expect('...nobody when it is not one''s group', test.warned('live_group(%L, %L)', test.id('thea')::text, test.direct()), '');
select test.did('quim', format('select invite_group(%L, ''Iron Vale'')', test.direct()));
create function test.last_group_invite() returns text language sql stable as $$ select max(id)::text from public.group_messages where game_name is not null; $$;
select test.expect('Rosa answers the invitation of the group: all the others',
    test.warned('live_group_invite(%L, %L)', test.id('rosa')::text, test.last_group_invite()), 'paz, quim');
select test.expect('...not when a stranger says they answer', test.warned('live_group_invite(%L, %L)', test.id('thea')::text, test.last_group_invite()), '');
select test.did('rosa', format('select send_group_message(%L, ''hello'', ''rosa-1'')', test.direct()));
select test.expect('A message is not an invitation: nobody',
    test.warned('live_group_invite(%L, %L)', test.id('paz')::text, (select max(id)::text from public.group_messages where body = 'hello')), '');

select test.did('rosa', format('select block_player(%L)', test.id('paz')));
select test.expect('Rosa blocked Paz: not warned of what Paz does', test.warned('live_group(%L, %L)', test.id('paz')::text, test.direct()), 'quim');
select test.expect('...nor by a message of their own', test.warned('live_friend(%L, %L)', test.id('paz')::text, test.id('rosa')::text), '');
select test.did('quim', format('select leave_group(%L)', test.direct()));
select test.expect('Quim left: warned no more, and warns nobody', test.warned('live_group(%L, %L)', test.id('quim')::text, test.direct()), '');

select test.expect_refused('A player cannot ask who is in a group', test.did('thea', format('select live_group(%L, %L)', test.id('paz'), test.direct())));
select test.expect_refused('...nor who are friends', test.did('thea', format('select live_friend(%L, %L)', test.id('paz'), test.id('quim'))));
select test.expect_refused('...nor who sent an invitation', test.did('thea', format('select live_invite(%L, %L)', test.id('quim'), test.last_invite())));
select test.expect_refused('...nor who may answer one', test.did('thea', format('select live_group_invite(%L, %L)', test.id('rosa'), test.last_group_invite())));
