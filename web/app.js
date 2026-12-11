const $ = (selector) => document.querySelector(selector);
const state = { fixtures: [], selected: null, teams: [] };

async function api(path, options) {
  const response = await fetch(path, options);
  const body = await response.json();
  if (!response.ok) throw new Error(body.error || 'İstek tamamlanamadı.');
  return body;
}

function toast(message, isError = false) {
  const element = $('#toast');
  element.textContent = message;
  element.classList.toggle('error', isError);
  element.classList.add('show');
  window.setTimeout(() => element.classList.remove('show'), 2800);
}

function formatDate(iso) {
  return new Intl.DateTimeFormat('tr-TR', { dateStyle: 'medium', timeStyle: 'short' })
    .format(new Date(iso));
}

function renderTeams() {
  for (const selector of [$('#home-team'), $('#away-team')]) {
    selector.replaceChildren(new Option('Takım seç', ''), ...state.teams.map((team) => new Option(team, team)));
    selector.disabled = state.teams.length === 0;
  }
  if (state.teams.length > 1) $('#away-team').selectedIndex = 2;
}

function renderFixtures() {
  $('#fixture-count').textContent = `${state.fixtures.length} maç`;
  const list = $('#fixture-list');
  if (!state.fixtures.length) {
    list.innerHTML = '<div class="empty-state">Henüz fikstür eklenmedi. Yukarıdan ev sahibi, deplasman ve maç saatini seç.</div>';
    return;
  }
  list.replaceChildren(...state.fixtures.map((fixture) => {
    const item = document.createElement('button');
    item.type = 'button';
    item.className = `fixture-item${state.selected === fixture.id ? ' selected' : ''}`;
    item.innerHTML = `<span class="fixture-teams"></span><span class="fixture-date"></span><span class="fixture-arrow">›</span><span class="delete-fixture" title="Fikstürü sil" aria-label="Fikstürü sil">×</span>`;
    item.querySelector('.fixture-teams').textContent = `${fixture.home_team} — ${fixture.away_team}`;
    item.querySelector('.fixture-date').textContent = formatDate(fixture.kickoff_iso);
    item.addEventListener('click', (event) => {
      if (event.target.closest('.delete-fixture')) {
        event.stopPropagation();
        removeFixture(fixture.id);
      } else {
        selectFixture(fixture.id);
      }
    });
    return item;
  }));
}

async function selectFixture(id) {
  state.selected = id;
  renderFixtures();
  $('#placeholder').classList.add('hidden');
  $('#prediction').classList.remove('hidden');
  $('#match-title').textContent = 'Tahmin hesaplanıyor…';
  try {
    const data = await api(`/api/predict?id=${encodeURIComponent(id)}`);
    renderPrediction(data);
  } catch (error) {
    $('#match-title').textContent = 'Tahmin üretilemedi';
    $('#match-date').textContent = error.message;
    toast(error.message, true);
  }
}

function renderPrediction(data) {
  $('#match-title').textContent = `${data.home_team} — ${data.away_team}`;
  $('#match-date').textContent = formatDate(data.kickoff_iso);
  const p = data.probabilities;
  const values = [p.home_win, p.draw, p.away_win].map((value) => value * 100);
  $('#home-prob').textContent = `${values[0].toFixed(1)}%`;
  $('#draw-prob').textContent = `${values[1].toFixed(1)}%`;
  $('#away-prob').textContent = `${values[2].toFixed(1)}%`;
  $('#bar-home').style.width = `${values[0]}%`;
  $('#bar-draw').style.width = `${values[1]}%`;
  $('#bar-away').style.width = `${values[2]}%`;
  $('#xg-home-name').textContent = data.home_team;
  $('#xg-away-name').textContent = data.away_team;
  $('#xg-home').textContent = data.expected_goals.home.toFixed(2);
  $('#xg-away').textContent = data.expected_goals.away.toFixed(2);
  $('#scorelines').replaceChildren(...data.likely_scorelines.map((score) => {
    const card = document.createElement('div');
    card.className = 'scoreline';
    const label = document.createElement('strong');
    label.textContent = `${score.home} – ${score.away}`;
    const chance = document.createElement('span');
    chance.textContent = `${(score.probability * 100).toFixed(1)}%`;
    card.append(label, chance);
    return card;
  }));
  $('#cutoff-text').textContent = `${formatDate(data.kickoff_iso)} öncesi · Son bilinen sonuç: ${formatDate(data.latest_result_iso)}`;
}

async function loadFixtures() {
  state.fixtures = await api('/api/fixtures');
  if (!state.fixtures.some((fixture) => fixture.id === state.selected)) state.selected = null;
  renderFixtures();
}

async function removeFixture(id) {
  try {
    await api(`/api/fixtures?id=${encodeURIComponent(id)}`, { method: 'DELETE' });
    if (state.selected === id) {
      state.selected = null;
      $('#prediction').classList.add('hidden');
      $('#placeholder').classList.remove('hidden');
    }
    await loadFixtures();
    toast('Fikstür silindi.');
  } catch (error) { toast(error.message, true); }
}

async function loadMetrics() {
  try {
    const metrics = await api('/api/metrics');
    $('#metrics').innerHTML = `
      <div class="metric"><span>TEST MAÇI</span><strong>${metrics.matches}</strong></div>
      <div class="metric"><span>LOG LOSS</span><strong>${metrics.model_log_loss.toFixed(3)}</strong><small>Referans ${metrics.baseline_log_loss.toFixed(3)}</small></div>
      <div class="metric"><span>BRIER SKORU</span><strong>${metrics.model_brier.toFixed(3)}</strong><small>Referans ${metrics.baseline_brier.toFixed(3)}</small></div>`;
  } catch (_) { /* Prediction remains available if the historical evaluation is unavailable. */ }
}

$('#fixture-form').addEventListener('submit', async (event) => {
  event.preventDefault();
  const home = $('#home-team').value;
  const away = $('#away-team').value;
  if (home === away) return toast('Ev sahibi ve deplasman takımları farklı olmalı.', true);
  const kickoff = $('#kickoff').value;
  try {
    const fixture = await api('/api/fixtures', {
      method: 'POST', headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ home_team: home, away_team: away, kickoff_local: kickoff }),
    });
    $('#kickoff').value = '';
    await loadFixtures();
    toast('Fikstür eklendi.');
    await selectFixture(fixture.id);
  } catch (error) { toast(error.message, true); }
});

$('#refresh-fixtures').addEventListener('click', () => loadFixtures().catch((error) => toast(error.message, true)));

$('#import-live').addEventListener('click', async () => {
  const button = $('#import-live');
  button.disabled = true;
  button.textContent = 'Fikstürler alınıyor…';
  try {
    const result = await api('/api/live-fixtures');
    await loadFixtures();
    toast(`${result.imported} fikstür eklendi; eski sezon verisinde olmayan ${result.skipped_unknown_teams} takım eşleşmesi atlandı.`);
  } catch (error) {
    toast(error.message, true);
  } finally {
    button.disabled = false;
    button.textContent = '↻ Güncel fikstürleri internetten getir';
  }
});

async function init() {
  try {
    const [teams] = await Promise.all([api('/api/teams'), loadFixtures(), loadMetrics()]);
    state.teams = teams;
    renderTeams();
  } catch (error) { toast(error.message, true); }
}
init();
