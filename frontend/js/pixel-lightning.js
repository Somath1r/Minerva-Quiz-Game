document.addEventListener('DOMContentLoaded', () => {
    const lightning = document.querySelector('.pixel-lightning');
    const bolt = document.querySelector('.pixel-bolt');

    if (!lightning || !bolt) return;

    function triggerLightning() {
        lightning.classList.remove('active');

        // Posisi petir berubah secara acak
        bolt.style.left = `${25 + Math.random() * 55}%`;
        bolt.style.top = `${5 + Math.random() * 20}%`;

        // Ulangi animasi
        void lightning.offsetWidth;
        lightning.classList.add('active');

        const nextDelay = 6000 + Math.random() * 10000;
        setTimeout(triggerLightning, nextDelay);
    }

    setTimeout(triggerLightning, 3000);
});