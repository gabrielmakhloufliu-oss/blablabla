import * as THREE from 'three';

const byId = (id) => document.getElementById(id);

function fmtTime(t) {
  if (t === null || t === undefined) return '—';
  const m = Math.floor(t / 60);
  const s = t - m * 60;
  return `${m}:${s < 10 ? '0' : ''}${s.toFixed(1)}`;
}

export class HUD {
  constructor(track) {
    this.el = {
      pos: byId('position'),
      lap: byId('lap'),
      time: byId('raceTime'),
      best: byId('bestLap'),
      speed: byId('speed'),
      gear: byId('gear'),
      revfill: byId('revfill'),
      countdown: byId('countdown'),
      hint: byId('hint'),
      results: byId('results'),
      resultsBody: byId('resultsBody')
    };
    this.canvas = byId('minimap');
    this.ctx = this.canvas.getContext('2d');

    let minX = Infinity, maxX = -Infinity, minZ = Infinity, maxZ = -Infinity;
    for (const p of track.points) {
      minX = Math.min(minX, p.x); maxX = Math.max(maxX, p.x);
      minZ = Math.min(minZ, p.z); maxZ = Math.max(maxZ, p.z);
    }
    const size = 170, margin = 14;
    const scale = (size - margin * 2) / Math.max(maxX - minX, maxZ - minZ);
    this.project = (x, z) => [
      margin + (x - minX) * scale + (size - margin * 2 - (maxX - minX) * scale) / 2,
      size - (margin + (z - minZ) * scale + (size - margin * 2 - (maxZ - minZ) * scale) / 2)
    ];
    this.mapPts = track.points.filter((_, i) => i % 6 === 0).map((p) => this.project(p.x, p.z));
    this.startPt = this.project(track.points[0].x, track.points[0].z);
  }

  update({ speed, lap, laps, rank, total, time, best }) {
    this.el.speed.textContent = Math.round(Math.abs(speed) * 3.6);
    this.el.gear.textContent = speed < -0.5 ? 'R' : (Math.abs(speed) < 0.5 ? 'N' : String(1 + Math.min(5, Math.floor(Math.abs(speed) / 11))));
    const inGear = Math.abs(speed) / 11;
    const rpm = Math.abs(speed) < 0.5 ? 0 : (speed < -0.5 ? Math.min(Math.abs(speed) / 14, 1) : inGear - Math.floor(inGear));
    this.el.revfill.style.width = `${Math.round((0.15 + rpm * 0.85) * 100)}%`;
    this.el.lap.textContent = `TOUR ${Math.min(Math.max(lap + 1, 1), laps)}/${laps}`;
    this.el.pos.textContent = `P${rank}`;
    this.el.time.textContent = fmtTime(time);
    this.el.best.textContent = best === null ? 'MEILLEUR TOUR —' : `MEILLEUR TOUR ${fmtTime(best)}`;
  }

  setCountdown(value) {
    const el = this.el.countdown;
    if (value === null) {
      el.classList.remove('show');
      return;
    }
    el.textContent = value;
    el.classList.add('show');
  }

  fadeHint() {
    this.el.hint.style.opacity = '0';
  }

  drawMinimap(playerPos, opponents) {
    const g = this.ctx;
    g.clearRect(0, 0, 170, 170);
    g.beginPath();
    this.mapPts.forEach(([x, y], i) => (i ? g.lineTo(x, y) : g.moveTo(x, y)));
    g.closePath();
    g.strokeStyle = 'rgba(0,0,0,0.55)';
    g.lineWidth = 7;
    g.stroke();
    g.strokeStyle = '#c8cfd6';
    g.lineWidth = 4;
    g.stroke();
    g.fillStyle = '#f2f4f6';
    g.beginPath();
    g.arc(this.startPt[0], this.startPt[1], 3, 0, Math.PI * 2);
    g.fill();
    for (const o of opponents) {
      const [x, y] = this.project(o.pos.x, o.pos.z);
      g.fillStyle = o.cssColor;
      g.beginPath();
      g.arc(x, y, 4, 0, Math.PI * 2);
      g.fill();
    }
    const [px, py] = this.project(playerPos.x, playerPos.z);
    g.fillStyle = '#ffffff';
    g.strokeStyle = '#101215';
    g.lineWidth = 2;
    g.beginPath();
    g.arc(px, py, 5, 0, Math.PI * 2);
    g.fill();
    g.stroke();
  }

  showResults(rows) {
    this.el.resultsBody.innerHTML = rows
      .map((r, i) => `
        <div class="row${r.isPlayer ? ' me' : ''}">
          <span class="pos">P${i + 1}</span>
          <span class="dot" style="background:${r.cssColor}"></span>
          <span class="name">${r.name}</span>
          <span class="time">${r.finished ? fmtTime(r.finishTime) : 'en course'}</span>
        </div>`)
      .join('');
    this.el.results.classList.remove('hidden');
  }
}
