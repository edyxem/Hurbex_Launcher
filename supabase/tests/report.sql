\pset footer off
\pset null ''
\echo
select case when ok then 'ok' else 'FAILED' end as result, label, case when ok then '' else left(got, 110) end as got
from test.checks order by n;
select count(*) filter (where ok) as passed, count(*) filter (where not ok) as failed from test.checks;
