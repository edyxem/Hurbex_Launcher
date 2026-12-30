-- The name taken from Discord (20261230060000_discord_name.sql).
\o /dev/null
-- A player who has just signed in with Discord: an account, no Hurbex name yet.
create function test.join_discord(player text, discord_name jsonb) returns void language plpgsql as $$
declare new_id uuid;
begin
    insert into auth.users (email) values (player || '@discord.invalid') returning id into new_id;
    insert into test.players values (player, new_id);
    insert into auth.identities values (new_id, 'discord', player, discord_name);
end; $$;
select test.join_discord('dora', '{"full_name": "Dora.K_92", "name": "Dora.K_92#0"}');
select test.expect('With Discord: the name is there at the first question', test.sync('dora', '{name}'), 'dora.k_92');
select test.expect('...and does not change afterwards', test.sync('dora', '{name}'), 'dora.k_92');
select test.expect('...friends see the games by default', test.sync('dora', '{sharing}'), 'true');
select test.expect('Dora changes it', test.did('dora', $$select choose_name('dora')$$), 'ok');
select test.expect('...Discord does not take it back', test.sync('dora', '{name}'), 'dora');

select test.join_discord('dora2', '{"full_name": "dora"}');
select test.expect('The name is taken: four digits after it', (test.sync('dora2', '{name}') ~ '^dora[0-9]{4}$')::text, 'true');
select test.join_discord('old', '{"name": "Vieux Joueur#1234"}');
select test.expect('An old Discord name with a number', test.sync('old', '{name}'), 'vieuxjoueur');
select test.join_discord('odd', '{"full_name": "日本"}');
select test.expect('Nothing usable in it: a name is made', (test.sync('odd', '{name}') ~ '^player[0-9]{4}$')::text, 'true');
select test.join_discord('long', '{"full_name": "abcdefghijklmnopqrstuvwxyz"}');
select test.expect('Too long: cut', test.sync('long', '{name}'), 'abcdefghijklmnopqrst');

insert into auth.users (email) values ('mail@test.invalid');
insert into test.players select 'mail', id from auth.users where email = 'mail@test.invalid';
select test.expect('With an e-mail: a name is asked', coalesce(test.sync('mail', '{name}'), 'none'), 'none');
select test.expect_refused('A stranger cannot take a name', test.did(null, 'select private.take_discord_name()'));
select test.expect_refused('Nobody reads what Discord said', test.did('dora', 'select count(*) from auth.identities'));
\o
