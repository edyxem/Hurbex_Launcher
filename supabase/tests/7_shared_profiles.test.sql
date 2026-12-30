-- The library and the figures shown to friends (20261230100000_shared_profiles.sql).
\o /dev/null
select test.join_hurbex('tess'); select test.join_hurbex('ugo'); select test.join_hurbex('vera'); select test.join_hurbex('wim');
select test.befriend('tess', 'ugo');
select test.befriend('ugo', 'vera');
create function test.library_of(player text, friend text) returns text language sql as $$
    select test.did(player, format('select coalesce(get_library(%L), ''private'')', test.id(friend)));
$$;
select test.expect('Private at the start: the library', test.sync('tess', '{library_shown}'), 'false');
select test.expect('...and the figures', test.sync('tess', '{figures_shown}'), 'false');
select test.did('tess', $$select set_library(E'Ember Rift\nIron Vale')$$);
select test.did('tess', 'select set_figures(7, 120, 4)');
select test.expect('Sent all the same: nothing is kept', (select count(*)::text from public.shared_profiles where user_id = test.id('tess')), '0');
select test.expect('...Ugo sees no library', test.sync('ugo', '{friends,0,library}'), null);

select test.did('tess', 'select set_shown(true, false)');
select test.did('tess', $$select set_library(E'Ember Rift\nIron Vale')$$);
select test.did('tess', 'select set_figures(7, 120, 4)');
select test.expect('Library shown: Tess is told so', test.sync('tess', '{library_shown}'), 'true');
select test.expect('...Ugo gets its fingerprint', test.sync('ugo', '{friends,0,library}'), md5(E'Ember Rift\nIron Vale'));
select test.expect('...and the games', test.library_of('ugo', 'tess'), E'Ember Rift\nIron Vale');
select test.expect('...but not the figures, still private', test.sync('ugo', '{friends,0,figures}'), null);
select test.expect('Vera, a friend of her friend: nothing', test.library_of('vera', 'tess'), 'private');
select test.did('vera', $$select ask_friend('tess')$$);
select test.expect('A request does not open it', test.library_of('vera', 'tess'), 'private');
select test.did('tess', format('select end_friendship(%L)', test.id('vera')));
select test.did('ugo', format('select create_group(''Shelf'', array[%L, %L]::uuid[])', test.id('tess'), test.id('vera')));
select test.expect('...nor being in the same group', test.library_of('vera', 'tess'), 'private');
select test.expect('Wim, a stranger, never', test.library_of('wim', 'tess'), 'private');

select test.did('tess', 'select set_shown(true, true)');
select test.did('tess', 'select set_figures(7, 120, 4)');
select test.expect('Figures shown: Ugo sees them', test.sync('ugo', '{friends,0,figures}'), '{"hours": 120, "level": 7, "badges": 4}');
select test.expect('...and the library is still there', test.library_of('ugo', 'tess'), E'Ember Rift\nIron Vale');
select test.did('tess', $$select set_library('')$$);
select test.expect('No game installed is not "private"', test.sync('ugo', '{friends,0,library}'), md5(''));
select test.did('tess', $$select set_library('Iron Vale')$$);

select test.did('tess', 'select set_shown(false, true)');
select test.expect('Private again: erased from the server', (select count(*)::text from public.shared_profiles where user_id = test.id('tess') and games is null and hash is null), '1');
select test.expect('...gone for Ugo', test.library_of('ugo', 'tess'), 'private');
select test.did('tess', $$select set_library('Iron Vale')$$);
select test.expect('...and a late sending is not kept', test.library_of('ugo', 'tess'), 'private');
select test.expect_refused('Not even around the functions', test.did('tess', format('update shared_profiles set games = ''x'' where user_id = %L', test.id('tess'))));
select test.did('tess', 'select set_shown(true, false)');
select test.expect('Shown again: empty until the games are sent again', test.library_of('ugo', 'tess'), 'private');
select test.expect('Figures private: erased too', (select coalesce(level, hours, badges)::text from public.shared_profiles where user_id = test.id('tess')), null);

select test.expect_refused('Too long a list: refused', test.did('tess', 'select set_library(repeat(''a'', 131073))'));
select test.expect_refused('A level that cannot be: refused', test.did('tess', 'update shared_profiles set figures_shown = true, level = -1 where user_id = auth.uid()'));
select test.did('tess', $$select set_library('Iron Vale')$$);
select test.expect_refused('Nobody opens the library of another player', test.did('ugo', format('update shared_profiles set library_shown = true where user_id = %L', test.id('tess'))));
select test.expect_refused('...nor writes in it', test.did('ugo', format('update shared_profiles set games = ''x'' where user_id = %L', test.id('tess'))));
select test.expect_refused('...nor adds one for them', test.did('ugo', format('insert into shared_profiles (user_id, library_shown) values (%L, true)', test.id('vera'))));
select test.expect_refused('A stranger reads nothing', test.did(null, 'select count(*) from shared_profiles'));
select test.expect_refused('...nor calls the function', test.did(null, format('select get_library(%L)', test.id('tess'))));
select test.did('ugo', format('select end_friendship(%L)', test.id('tess')));
select test.expect('No longer friends: Ugo sees nothing more', test.library_of('ugo', 'tess'), 'private');
\o
