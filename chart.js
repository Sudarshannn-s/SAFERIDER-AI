const MAX_POINTS = 5;

let labels = [];
let tempData = [];
let coData = [];
let smokeData = [];

const tempChart = new Chart(document.getElementById("tempChart"), {
    type: "line",
    data: {
        labels: labels,
        datasets: [{
            label: "Temperature (°C)",
            data: tempData,
            borderWidth: 2
        }]
    }
});

const gasChart = new Chart(document.getElementById("gasChart"), {
    type: "line",
    data: {
        labels: labels,
        datasets: [
            { label: "CO", data: coData, borderWidth: 2 },
            { label: "Smoke", data: smokeData, borderWidth: 2 }
        ]
    }
});

function updateData() {
    fetch("/data")
        .then(r => r.json())
        .then(d => {

            const time = new Date().toLocaleTimeString();

            labels.push(time);
            tempData.push(d.temp);
            coData.push(d.co);
            smokeData.push(d.smoke);

            if (labels.length > MAX_POINTS) {
                labels.shift();
                tempData.shift();
                coData.shift();
                smokeData.shift();
            }

            document.getElementById("temp").innerText = d.temp;
            document.getElementById("co").innerText = d.co;
            document.getElementById("smoke").innerText = d.smoke;
            document.getElementById("relay").innerText = d.relay;

            const s = document.getElementById("status");
            s.innerText = d.status;

            s.className = "status " +
                (d.status.includes("THERMAL") ? "danger" :
                 d.status.includes("MOTOR") ? "warning" :
                 d.status.includes("GAS") ? "gas" : "normal");

            tempChart.update();
            gasChart.update();
        });
}

setInterval(updateData, 2000);
