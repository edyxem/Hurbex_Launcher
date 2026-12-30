-- Profile photos (20261230090000_photos.sql).
\o /dev/null
select test.join_hurbex('pia'); select test.join_hurbex('quin'); select test.join_hurbex('remy'); select test.join_hurbex('sol');
select test.befriend('pia', 'quin');
select test.befriend('quin', 'remy');
-- A JPEG begins with ff d8 ff; the rest does not matter here.
create function test.jpeg(size int, start bytea default '\xffd8ff') returns text language sql as $$
    select encode(start || decode(repeat('ab', size - 3), 'hex'), 'base64');
$$;
create function test.photo_of(player text, friend text) returns text language sql as $$
    select test.did(player, format('select coalesce(get_photos(array[%L]::uuid[]) #>> ''{0,photo}'', ''none'')', test.id(friend)));
$$;
select test.expect('No photo yet: nothing is said', test.sync('pia', '{photo}'), null);
select test.expect('Pia sends a photo: its fingerprint', (test.did('pia', format('select set_photo(%L)', test.jpeg(500))) ~ '^[0-9a-f]{32}$')::text, 'true');
select test.expect('...she sees it', test.sync('pia', '{photo}'), left(encode(sha256(decode(test.jpeg(500), 'base64')), 'hex'), 32));
select test.expect('...Quin, her friend, is told', test.sync('quin', '{friends,0,photo}'), test.sync('pia', '{photo}'));
select test.expect('...and receives it whole', (test.did('quin', format('select get_photos(array[%L]::uuid[]) #>> ''{0,image}''', test.id('pia'))) = test.jpeg(500))::text, 'true');
select test.expect('Remy does not know her: nothing', test.photo_of('remy', 'pia'), 'none');
select test.did('remy', $$select ask_friend('pia')$$);
select test.expect('A request does not open it', test.photo_of('remy', 'pia'), 'none');
select test.expect('...nor shows Remy''s to her', test.sync('pia', '{requests,0,photo}'), null);
select test.did('pia', format('select end_friendship(%L)', test.id('remy')));
select test.did('quin', format('select create_group(''Photo'', array[%L, %L]::uuid[])', test.id('pia'), test.id('remy')));
select test.expect('In the same group: Remy sees it', (test.photo_of('remy', 'pia') = test.sync('pia', '{photo}'))::text, 'true');
select test.expect('...and is told with the group', (test.did('remy', $$select m ->> 'photo' from jsonb_array_elements(sync_friends() #> '{groups,0,members}') m where m ->> 'name' = 'pia'$$) = test.sync('pia', '{photo}'))::text, 'true');
select test.expect('Sol never does', test.photo_of('sol', 'pia'), 'none');

select test.expect_refused('Too big: refused', test.did('pia', format('select set_photo(%L)', test.jpeg(40961))));
select test.expect_refused('Not a JPEG: refused', test.did('pia', format('select set_photo(%L)', test.jpeg(500, '\x89504e'))));
select test.expect_refused('Not base64: refused', test.did('pia', 'select set_photo(''***'')'));
select test.expect_refused('Nobody changes the photo of another player', test.did('quin', format('update photos set image = null where user_id = %L', test.id('pia'))));
select test.expect_refused('...nor adds one for them', test.did('quin', format('insert into photos (user_id, image) values (%L, null)', test.id('sol'))));
select test.expect('Her photo is still there', (test.sync('quin', '{friends,0,photo}') = test.sync('pia', '{photo}'))::text, 'true');
select test.expect_refused('A stranger reads none', test.did(null, 'select count(*) from photos'));
select test.expect_refused('...nor calls the function', test.did(null, 'select get_photos(array[]::uuid[])'));

select test.expect('Pia takes it away', test.did('pia', 'select set_photo(null)'), '');
select test.expect('...known as taken away, not as "never chosen"', test.sync('pia', '{photo}'), '');
select test.expect('...gone for Quin', test.photo_of('quin', 'pia'), 'none');
\o
