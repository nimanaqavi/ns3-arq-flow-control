/*
 * Selective Repeat (SR) ARQ Simulation
 * Author: Nima_naqavi
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/internet-module.h"
#include <map>
#include <iostream>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE ("Selective_Repeat_simulation");


class SrHeader : public Header {
public:
    SrHeader () : seq_id (0), ack_flag (0) {}
    
    void SetSeq (uint32_t s) { seq_id = s; }
    uint32_t GetSeq () const { return seq_id; }
    
    void SetAckFlag (bool ack) { ack_flag = ack; }
    bool IsAckPkt () const { return ack_flag; }
    
    static TypeId GetTypeId (void) {
        static TypeId tid = TypeId ("ns3::SrHeader").SetParent<Header> ().AddConstructor<SrHeader> ();
        return tid;
    }
    
    virtual TypeId GetInstanceTypeId (void) const { 
        return GetTypeId (); 
    }
    
    virtual uint32_t GetSerializedSize (void) const { 
        return sizeof(seq_id) + 1; 
    }
    
    virtual void Serialize (Buffer::Iterator start) const { 
        start.WriteHtonU32 (seq_id); 
        start.WriteU8 (ack_flag); 
    }
    
    virtual uint32_t Deserialize (Buffer::Iterator start) { 
        seq_id = start.ReadNtohU32 (); 
        ack_flag = start.ReadU8 (); 
        return GetSerializedSize (); 
    }
    
    virtual void Print (std::ostream &os) const { 
        os << "Seq:" << seq_id << " ACK:" << ack_flag; 
    }
    
private:
    uint32_t seq_id; 
    uint8_t ack_flag;
};

class SrSender : public Application {
public:
    SrSender () : active (false), w_size (4), base_ptr (0), next_ptr (0), max_pkts (10000) {}
    
    void SetupApp (Ptr<Socket> sock, Address addr, uint32_t winSize) { 
        my_socket = sock; 
        dest_addr = addr; 
        w_size = winSize; 
    }
    
protected:
    virtual void StartApplication (void) { 
        active = true; 
        my_socket->Connect (dest_addr); 
        my_socket->SetRecvCallback (MakeCallback (&SrSender::GetAck, this)); 
        SendPkts (); 
    }
    
    virtual void StopApplication (void) { 
        active = false; 
        if (timer_ev.IsPending ()) {
            timer_ev.Cancel (); 
        }
    }
    
private:
    void SendPkts () {
        if (!active) return;
        
        while (next_ptr < base_ptr + w_size && next_ptr < max_pkts) {
            SendOnePacket (next_ptr);
            
            if (base_ptr == next_ptr) {
                StartMyTimer ();
            }
            next_ptr++;
        }
    }
    
    void SendOnePacket (uint32_t sq) {
        Ptr<Packet> p = Create<Packet> (1000); 
        SrHeader h; 
        h.SetSeq (sq); 
        h.SetAckFlag (false); 
        p->AddHeader (h);
        
        my_socket->Send (p);
        std::cout << ">> [Sender] Packet Sent: " << sq << std::endl;
    }
    
    void StartMyTimer () {
        if (timer_ev.IsPending ()) {
            timer_ev.Cancel ();
        }
        timer_ev = Simulator::Schedule (Seconds (0.2), &SrSender::OnTimeout, this);
    }
    
    void OnTimeout () {
        std::cout << "!! [Sender] Timeout! Retransmitting base: " << base_ptr << std::endl;
        // faghat base ro mifreste dobare
        SendOnePacket (base_ptr); 
        StartMyTimer ();
    }
    
    void GetAck (Ptr<Socket> sock) {
        Ptr<Packet> p;
        while ((p = sock->Recv ())) {
            SrHeader h; 
            p->RemoveHeader (h);
            
            if (h.IsAckPkt ()) {
                uint32_t a_num = h.GetSeq ();
                std::cout << "<< [Sender] ACK Received for: " << a_num << std::endl;
                
                ack_map[a_num] = true; // tik khord
                
                // shift dadan panjare agar base ack shode bashe
                if (a_num == base_ptr) {
                    while (ack_map[base_ptr]) { 
                        base_ptr++; 
                    }
                    
                    if (base_ptr == next_ptr) {
                        timer_ev.Cancel ();
                    } 
                    else {

StartMyTimer ();
                    }
                }
                SendPkts ();
            }
        }
    }
    
    Ptr<Socket> my_socket; 
    Address dest_addr; 
    bool active; 
    uint32_t w_size; 
    uint32_t base_ptr; 
    uint32_t next_ptr; 
    uint32_t max_pkts; 
    EventId timer_ev;
    std::map<uint32_t, bool> ack_map; // map baraye negahdashtan ack ha
};

class SrReceiver : public Application {
public:
    SrReceiver () {}
    
    void SetupApp (Ptr<Socket> sock) { 
        r_socket = sock; 
    }
    
protected:
    virtual void StartApplication (void) { 
        r_socket->Listen (); 
        r_socket->SetRecvCallback (MakeCallback (&SrReceiver::ProcessPkt, this)); 
    }
    
private:
    void ProcessPkt (Ptr<Socket> sock) {
        Ptr<Packet> p; 
        Address sender_addr;
        
        while ((p = sock->RecvFrom (sender_addr))) {
            SrHeader h; 
            p->RemoveHeader (h);
            uint32_t sq = h.GetSeq ();
            
            std::cout << "-- [Receiver] Packet Received: " << sq << std::endl;
            
            // to SR harchi miad ro ack mikonim
            SendAckBack (sock, sender_addr, sq);
        }
    }
    
    void SendAckBack (Ptr<Socket> sock, Address to_addr, uint32_t sq) {
        Ptr<Packet> rep = Create<Packet> (10); 
        SrHeader h; 
        h.SetSeq (sq); 
        h.SetAckFlag (true); 
        rep->AddHeader (h);
        
        sock->SendTo (rep, 0, to_addr);
    }
    
    Ptr<Socket> r_socket;
};

int main (int argc, char *argv[]) {
    double err_rate = 0.00001; 
    std::string link_delay = "10ms"; 
    uint32_t panjare = 4;
    
    CommandLine cmd; 
    cmd.AddValue ("ber", "Bit Error Rate", err_rate); 
    cmd.AddValue ("delay", "Delay kable ertebati", link_delay); 
    cmd.AddValue ("windowSize", "Window Size", panjare); 
    cmd.Parse (argc, argv);
    
    NodeContainer nodes; 
    nodes.Create (2);
    
    PointToPointHelper p2p; 
    p2p.SetDeviceAttribute ("DataRate", StringValue ("1Mbps")); 
    p2p.SetChannelAttribute ("Delay", StringValue (link_delay));
    
    NetDeviceContainer net_devs = p2p.Install (nodes);
    
    Ptr<RateErrorModel> err_mod = CreateObject<RateErrorModel> (); 
    err_mod->SetAttribute ("ErrorRate", DoubleValue (err_rate)); 
    err_mod->SetAttribute ("ErrorUnit", StringValue ("ERROR_UNIT_BIT"));
    net_devs.Get (1)->SetAttribute ("ReceiveErrorModel", PointerValue (err_mod));
    
    InternetStackHelper int_stack; 
    int_stack.Install (nodes);
    
    Ipv4AddressHelper ipv4; 
    ipv4.SetBase ("10.1.1.0", "255.255.255.0"); 
    Ipv4InterfaceContainer ifaces = ipv4.Assign (net_devs);
    
    // config sender
    Ptr<Socket> send_sock = Socket::CreateSocket (nodes.Get (0), TypeId::LookupByName ("ns3::UdpSocketFactory"));
    Ptr<SrSender> s_app = CreateObject<SrSender> (); 
    s_app->SetupApp (send_sock, InetSocketAddress (ifaces.GetAddress (1), 9), panjare);
    nodes.Get (0)->AddApplication (s_app); 
    s_app->SetStartTime (Seconds (1.0)); 
    s_app->SetStopTime (Seconds (15.0));
    
    // config receiver
    Ptr<Socket> rec_sock = Socket::CreateSocket (nodes.Get (1), TypeId::LookupByName ("ns3::UdpSocketFactory"));
    InetSocketAddress loc_bind = InetSocketAddress (Ipv4Address::GetAny (), 9); 
    rec_sock->Bind (loc_bind);
    Ptr<SrReceiver> r_app = CreateObject<SrReceiver> (); 
    r_app->SetupApp (rec_sock);
    nodes.Get (1)->AddApplication (r_app); 
    r_app->SetStartTime (Seconds (0.5)); 
    r_app->SetStopTime (Seconds (15.0));
    
    Simulator::Stop (Seconds (16.0)); 
    Simulator::Run (); 
    Simulator::Destroy ();
    
    return 0;
}