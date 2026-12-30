-- Small tools of the tests: test accounts, "do this as this player", and the list of checks.
create schema test;
create table test.checks (n serial primary key, label text not null, ok boolean not null, got text);
create table test.players (name text primary key, id uuid not null);

-- Creates an account with its Hurbex profile, as the sign-up of the app will do.
create function test.join_hurbex(player text) returns void language plpgsql as $$
declare new_id uuid;
begin
    insert into auth.users (email) values (player || '@test.invalid') returning id into new_id;
    insert into test.players values (player, new_id);
    perform test.did(player, format('insert into profiles (id, username) values (%L, %L)', new_id, player));
end; $$;

create function test.id(player text) returns uuid language sql stable as $$ select id from test.players where name = player; $$;

-- Runs one request exactly as the server runs it for a signed-in player: with the role
-- "authenticated" and their identity. Gives the value read, the number of rows changed
-- ("2 rows"), or "refused" and why. player = null: a stranger with the public key only.
create function test.did(player text, request text) returns text language plpgsql as $$
declare answer text; changed bigint;
begin
    perform set_config('request.jwt.claims', case when player is null then '{}' else json_build_object('sub', test.id(player))::text end, true);
    perform set_config('role', case when player is null then 'anon' else 'authenticated' end, true);
    if request ~* '^\s*(select|with)' then
        execute request into answer;
    else
        execute request;
        get diagnostics changed = row_count;
        answer := changed || ' rows';
    end if;
    perform set_config('role', 'none', true);
    return answer;
exception when others then
    perform set_config('role', 'none', true);
    return 'refused: ' || sqlerrm;
end; $$;

create function test.expect(label text, got text, wanted text) returns void language sql as $$
    insert into test.checks (label, ok, got) values (label, got is not distinct from wanted, got);
$$;
create function test.expect_refused(label text, got text) returns void language sql as $$
    insert into test.checks (label, ok, got) values (label, got like 'refused%' or got = '0 rows', got);
$$;
