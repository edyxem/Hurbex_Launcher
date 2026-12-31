-- The live connection (…_live.sql): who is here, who is warned, and that only the server may say it.
\o /dev/null
select test.join_hurbex(p) from unnest(array['lena', 'milo', 'nour', 'oana']) p;
select test.befriend('lena', 'milo');
select test.befriend('lena', 'nour');
select test.did('oana', 'select ask_friend(''lena'')'); -- asked, not accepted: not a friend

-- As the server asks: its own role, no player signed in.
create function test.server(request text) returns text language plpgsql as $$
declare answer text;
begin
    perform set_config('request.jwt.claims', '{"role":"service_role"}', true);
    perform set_config('role', 'service_role', true);
    execute request into answer;
    perform set_config('role', 'none', true);
    return answer;
exception when others then
    perform set_config('role', 'none', true);
    return 'refused: ' || sqlerrm;
end; $$;
create function test.names(players text) returns text language sql stable as $$
    select coalesce(string_agg(username, ', ' order by username), '') from public.profiles where id = any(players::uuid[]);
$$;
create function test.sees(viewer text, friend text, what text) returns text language sql as $$
    select test.did(viewer, format('select f ->> %L from jsonb_array_elements(sync_friends() -> ''friends'') f where f ->> ''name'' = %L', what, friend));
$$;

select test.expect('Lena arrives: her two friends are warned, not Oana who only asked',
    test.names(test.server(format('select live_seen(array[%L]::uuid[], true)', test.id('lena')))), 'milo, nour');
select test.expect('Milo sees her online', test.sees('milo', 'lena', 'online'), 'true');
select test.did('lena', 'select set_playing(''Iron Vale'', 1000)');
select test.expect('She plays: the same are warned', test.names(test.server(format('select live_friends(%L)', test.id('lena')))), 'milo, nour');
select test.expect('She leaves: they are warned', test.names(test.server(format('select live_seen(array[%L]::uuid[], false)', test.id('lena')))), 'milo, nour');
select test.expect('...offline at once', test.sees('milo', 'lena', 'online'), 'false');
select test.expect('...seen just now', (test.sees('milo', 'lena', 'last_seen')::bigint > private.millis(now() - interval '1 minute'))::text, 'true');
select test.server(format('select live_still_here(array[%L]::uuid[])', test.id('lena')));
select test.expect('Still connected after all: online again', test.sees('milo', 'lena', 'online'), 'true');
select test.expect('...and the game of before is not', coalesce(test.sees('milo', 'lena', 'playing'), 'none'), 'none');
select test.server(format('select live_seen(array[%L]::uuid[], false)', test.id('lena')));
select test.did('lena', 'select sync_friends()');
select test.expect('Her Hurbex asks by itself, without a connection: online', test.sees('milo', 'lena', 'online'), 'true');

select test.did('lena', 'select set_sharing(false)');
select test.expect('She shares nothing: nobody is warned of a game', test.names(test.server(format('select live_friends(%L)', test.id('lena')))), '');
select test.did('lena', 'select set_sharing(true)');
select test.did('lena', format('select block_player(%L)', test.id('nour')));
select test.expect('Nour is blocked: not warned any more', test.names(test.server(format('select live_friends(%L)', test.id('lena')))), 'milo');
select test.expect('An unknown player: nobody', test.names(test.server('select live_seen(array[gen_random_uuid()], true)')), '');

-- Nobody but the server.
select test.expect_refused('A player cannot say another one left', test.did('oana', format('select live_seen(array[%L]::uuid[], false)', test.id('lena'))));
select test.expect_refused('...nor that one is here', test.did('oana', format('select live_still_here(array[%L]::uuid[])', test.id('lena'))));
select test.expect_refused('...nor read whose friend one is', test.did('oana', format('select live_friends(%L)', test.id('lena'))));
select test.expect_refused('...nor by the inner function', test.did('oana', format('select private.friends_of(array[%L]::uuid[])', test.id('lena'))));
select test.expect_refused('A stranger neither', test.did(null, format('select live_friends(%L)', test.id('lena'))));
select test.expect_refused('A player cannot write "gone" themself', test.did('oana', 'update presence set gone = true'));

-- Not without end.
select test.did('milo', format('select set_playing(%L)', 'Game ' || n)) from generate_series(1, 20) n;
select test.expect('Twenty changes of game in a minute pass', (select game_name from presence where user_id = test.id('milo')), 'Game 20');
select test.expect_refused('...not one more', test.did('milo', 'select set_playing(''Game 21'')'));
\o
