-- Limits against abuse (20261230220000_limits.sql). Finn sends too much; Gwen is his friend.
\o /dev/null
select test.join_hurbex('finn'); select test.join_hurbex('gwen'); select test.join_hurbex('hugo');
select test.befriend('finn', 'gwen'); select test.befriend('finn', 'hugo');
-- Does the same thing `times` times (%s = the number of the time): how many were not refused.
create function test.passed(player text, times int, request text) returns int language sql as $$
    select count(*)::int from generate_series(1, times) i, lateral test.did(player, replace(request, '%s', i::text)) got where coalesce(got, '') not like 'refused%';
$$;
-- As if this much time had gone by.
create function test.later(player text, after interval) returns void language sql as $$
    update private.spent set since = since - after where user_id = test.id(player);
$$;
create function test.line() returns text language sql as $$ select format('select send_message(%L, ''line %%s'', ''limit-%s-%%s'')', test.id('gwen'), md5(random()::text)); $$;

select test.expect('30 messages in a minute pass, not one more', test.passed('finn', 35, test.line())::text, '30');
select test.expect('...the reason is said', test.did('finn', replace(test.line(), '%s', 'x')), 'refused: too_fast');
select test.expect('...only those 30 were written', (select count(*)::text from public.messages where sender = test.id('finn')), '30');
select test.expect('...writing in the table itself is no way around', left(test.did('finn', format('insert into messages (sender, recipient, body) values (%L, %L, ''hey'')', test.id('finn'), test.id('hugo'))), 17), 'refused: too_fast');
select test.expect('...Gwen is not slowed down', test.passed('gwen', 3, format('select send_message(%L, ''hey'', ''limit-gwen-%%s'')', test.id('finn')))::text, '3');
select test.later('finn', '1 minute');
select test.did('finn', format('select send_message(%L, ''again'', ''limit-same-key'')', test.id('gwen'))) from generate_series(1, 5);
select test.expect('The same message sent again counts once', (select count::text from private.spent where user_id = test.id('finn') and what = 'message' and span = '1 minute'), '1');
select test.later('finn', '1 minute');
select test.expect('A minute later he writes again', test.passed('finn', 5, test.line())::text, '5');
update private.spent set count = 500 where user_id = test.id('finn') and what = 'message' and span = '1 hour';
select test.expect('500 in an hour: no more, even after a minute', test.passed('finn', 1, test.line())::text, '0');
select test.later('finn', '1 hour');
select test.expect('...an hour later, yes', test.passed('finn', 1, test.line())::text, '1');
select test.later('finn', '1 day');

select test.expect('Invitations: 10 a minute', test.passed('finn', 15, format('select send_invite(%L, ''Ember Rift'')', test.id('gwen')))::text, '10');
select test.expect('Planned games: 10 a minute', test.passed('finn', 15, format('select plan_game(%L, ''Ember Rift'', 4102444800000)', test.id('gwen')))::text, '10');
select test.expect('Friend requests: 10 names a minute, found or not', test.passed('finn', 15, 'select ask_friend(''nobody%s'')')::text, '10');
select test.expect('Groups: 10 an hour', test.passed('finn', 15, format('select create_group(''G%%s'', array[%L, %L]::uuid[])', test.id('gwen'), test.id('hugo')))::text, '10');
select test.expect('Names: 10 changes an hour', (select count(*)::text from generate_series(1, 15) i, lateral test.did('finn', 'select choose_name(''finn' || i || ''')') got where got = 'ok'), '10');
select test.expect('...the same name again is no change', test.did('finn', 'select choose_name(''finn10'')'), 'ok');
select test.expect('Photos: 20 an hour', test.passed('finn', 25, 'select set_photo(null)')::text, '20');
select test.did('finn', 'select set_shown(true, false)');
select test.expect('Library: 60 an hour', test.passed('finn', 65, 'select set_library(''Game %s'')')::text, '60');
select test.expect('...sending the same one again does not count', test.passed('finn', 3, 'select set_library(''Game 60'')')::text, '3');
select test.expect('...blocking is never refused', test.passed('finn', 1, format('select block_player(%L)', test.id('hugo')))::text, '1');

select test.expect_refused('A player cannot read the counts', test.did('finn', 'select count(*) from private.spent'));
select test.expect_refused('...nor empty them', test.did('finn', 'delete from private.spent'));
select test.did('finn', format('delete from profiles where id = %L', test.id('finn')));
select test.expect('...even by deleting their profile', (select count(*)::text from private.spent where user_id = test.id('finn') and what = 'message'), '3');
select test.expect('What the server does itself is not counted', (select count(*)::text from private.spent where user_id is null), '0');
select test.did('gwen', 'select delete_account()');
select test.expect('Account deleted: its counts go too', (select count(*)::text from private.spent where user_id = test.id('gwen')), '0');
\o
