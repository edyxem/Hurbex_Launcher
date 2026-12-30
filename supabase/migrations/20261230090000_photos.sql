-- Profile photos (F-PL-10, before v1.1): always optional. Tested by supabase/tests/run.ps1.
-- Hurbex makes the picture before it is sent: a small square JPEG, drawn again, so without the
-- place, the date or the device a photo often carries. Who sees it: its player, their friends and
-- the members of their groups. NOT the people who only sent or received a request: nobody can show a
-- picture to somebody who did not accept them.
create table public.photos (
    user_id uuid primary key references public.profiles on delete cascade,
    -- null: the player took their photo away; the one of Discord must not come back by itself.
    image bytea check (octet_length(image) between 100 and 40960 and substring(image from 1 for 3) = '\xffd8ff'::bytea),
    hash text not null generated always as (coalesce(left(encode(sha256(image), 'hex'), 32), '')) stored
);
alter table public.photos enable row level security;
create policy "photos_read" on public.photos for select to authenticated
    using (user_id = auth.uid() or private.are_friends(auth.uid(), user_id) or private.same_group(auth.uid(), user_id));
create policy "photos_add" on public.photos for insert to authenticated with check (user_id = auth.uid());
create policy "photos_change" on public.photos for update to authenticated
    using (user_id = auth.uid()) with check (user_id = auth.uid());
revoke all on public.photos from anon, authenticated;
grant select, insert (user_id, image), update (image) on public.photos to authenticated;

-- The player's photo, in base64; null = none. Gives its fingerprint ('' = none).
create function public.set_photo(photo text) returns text language sql set search_path = '' as $$
    insert into public.photos (user_id, image) values (auth.uid(), decode(set_photo.photo, 'base64'))
        on conflict (user_id) do update set image = excluded.image
        returning hash;
$$;
-- The photos of these players, those this player may see: at most 20 at a time.
create function public.get_photos(players uuid[]) returns jsonb language sql stable set search_path = '' as $$
    select coalesce(jsonb_agg(jsonb_build_object('id', p.user_id, 'photo', p.hash, 'image', encode(p.image, 'base64'))), '[]')
        from public.photos p where p.user_id = any (players[1:20]) and p.image is not null;
$$;
revoke all on function public.set_photo(text), public.get_photos(uuid[]) from public, anon;
grant execute on function public.set_photo(text), public.get_photos(uuid[]) to authenticated;
