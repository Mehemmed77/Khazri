const clock = document.getElementById("clock");

async function poll() {
    try {
        const res = await fetch("/records", {
            method: "GET"
        });

        const json = await res.json();

        for(const node of json) {
            const selectedNode = document.getElementById(`node-${node.node_id}`);
            const selectedRow = document.getElementById(`row-${node.node_id}`);

            selectedNode.children[0].setAttribute("transform", `rotate(${node.direction})`);
            selectedRow.children[1].innerHTML = `${node.speed}`;
            selectedRow.children[2].innerHTML = `${node.direction}`;
            selectedRow.children[3].innerHTML = new Date(Number(`${node.sent_ts_ms}`))
                                       .toLocaleString("en-GB", { timeZone: "Asia/Baku" });
        };
    }

    catch (e) {
        console.error(e);
    }

    finally {

    }
}

setInterval(poll, 1000)