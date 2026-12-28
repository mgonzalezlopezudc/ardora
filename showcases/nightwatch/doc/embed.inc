<iframe title="Night Watch interactive replay" allowfullscreen
        style="display:block;width:100%;height:650px;border:0;border-radius:8px"></iframe>
<script>
{
    const box = document.currentScript.parentElement;
    const frame = box.querySelector("iframe");
    const scene = ["pass", "turn", "beam"].find(key => box.classList.contains(key));
    frame.src = box.querySelector("a.download").href + "#" + scene;
    window.addEventListener("message", event => {
        if (event.source === frame.contentWindow && Number.isFinite(event.data?.nightWatchHeight))
            frame.style.height = Math.min(1200, Math.max(450, event.data.nightWatchHeight)) + "px";
    });
}
</script>
